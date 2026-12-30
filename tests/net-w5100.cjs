// W5100 fixture on slot 2. Guest traffic goes through the indirect MMIO ports.
const chip=Buffer.alloc(32768), rx=[Buffer.alloc(0),Buffer.alloc(0)];
let fallback=false,commands=[],restart=0;
let mr=0,address=0,request='',upload='',user='',last=0;
const payload=Buffer.from('abcDEF12'.repeat(600)+'END\n');
function supply(s,data){
    const i=(s-1024)>>8;
    if(data)rx[i]=Buffer.concat([rx[i],Buffer.from(data)]);
    const pos=chip.readUInt16BE(s+40),n=Math.min(rx[i].length,2048);
    for(let k=0;k<n;k++)chip[0x6000+i*2048+((pos+k)&2047)]=rx[i][k];
    chip.writeUInt16BE(n,s+38);
    chip.writeUInt16BE(pos,s+42);
}
function udp(s,port,data){
    let peer=chip.subarray(s+12,s+16),answer;
    if(port===53){
        assert.deepEqual([...peer],[10,0,0,53]);
        assert.equal(data.subarray(12,-5).toString(),'\x03srv\x04test');
        answer=Buffer.concat([data,Buffer.from([192,12,0,1,0,1,0,0,0,60,0,4,10,0,0,7])]);
        answer[2]=129;answer[3]=128;answer[7]=1;
    }else{
        assert.equal(port,67);
        peer=Buffer.from([10,0,0,1]);
        answer=Buffer.from(data);answer[0]=2;answer.set([10,0,0,8],16);
        answer.set([53,1,data[242]===1?2:5,54,4,...peer,1,4,255,255,255,0,3,4,...peer,6,4,10,0,0,53,255],240);
    }
    supply(s,Buffer.concat([Buffer.from([...peer,0,port,answer.length>>8,answer.length&255]),answer]));
}
function send(s,data){
    const port=chip.readUInt16BE(s+16);
    if(chip[s]===2)return udp(s,port,data);
    if(s===1280){upload+=data.toString();return;}
    request+=data.toString();
    if(port===80||port===8080){
        if(!request.endsWith('\r\n\r\n'))return;
        assert.ok(request.includes('Host: srv.test'));
        const ok=request.includes('Authorization: Basic '+Buffer.from('joe:abc').toString('base64')+'\r\n');
        const size=request.includes('/short ')?9999:payload.length;
        supply(s,ok?Buffer.concat([Buffer.from('HTTP/1.0 200 OK\r\nContent-Length: '+size+'\r\n\r\n'),payload]):'HTTP/1.0 401 Unauthorized\r\n\r\n');
        chip[s+3]=28;request='';return;
    }
    assert.equal(port,21);
    if(!request.endsWith('\r\n'))return;
    const cmd=request.trim();request='';
    commands.push(cmd);
    if(cmd==='QUIT')supply(s,'221 Goodbye\r\n');
    else if(cmd.startsWith('PORT ')){
        assert.match(cmd,/^PORT 10,0,0,8,\d+,\d+$/);
        chip[1283]=23;chip.set([10,0,0,7],1292);
        supply(s,'200 Port set\r\n');
    }
    else if(cmd.startsWith('REST ')){
        restart=Number(cmd.slice(5));
        supply(s,'350 Restarting\r\n');
    }
    else if(cmd==='TYPE A')supply(s,'200 ASCII\r\n');
    else if(cmd==='PWD')supply(s,'257 "/pub"\r\n');
    else if(cmd.startsWith('RNFR '))supply(s,'350 Continue\r\n');
    else if(/^(CWD|CDUP|DELE|RMD|MKD|RNTO|SYST|NOOP|SIZE|MDTM)/.test(cmd))supply(s,'250 Done\r\n');
    else if(cmd==='EPSV'&&fallback)supply(s,'500 Not supported\r\n');
    else if(cmd==='PASV')supply(s,'227 Passive (10,0,0,7,17,148)\r\n');
    else if(/^(LIST|NLST)/.test(cmd)){
        supply(1280,'one.txt\r\ntwo.txt\r\n');chip[1283]=28;
        supply(s,'150 Opening\r\n226 Listed\r\n');
    }
    else if(cmd.startsWith('USER ')){user=cmd.slice(5);supply(s,'331 Password\r\n');}
    else if(cmd.startsWith('PASS '))supply(s,(user==='joe'&&cmd==='PASS abc'||user==='anonymous'&&cmd==='PASS apple@local')?'230 OK\r\n':'530 Refused\r\n');
    else if(cmd==='TYPE I')supply(s,'200 Binary\r\n');
    else if(cmd==='EPSV')supply(s,'229 EPSV (|||4500|)\r\n');
    else {
        assert.match(cmd,/^(RETR|STOR|APPE) /);
        if(cmd.startsWith('RETR')){supply(1280,cmd==="RETR text"?"foo\r\nbar\r\n":payload.subarray(restart));restart=0;chip[1283]=28;}
        supply(s,'150 Opening\r\n226 Complete\r\n');
    }
}
function command(s,v){
    const i=(s-1024)>>8;
    if(v===16){chip[s+3]=0;rx[i]=Buffer.alloc(0);}
    if(v===1){
        chip.fill(0,s+32,s+44);chip.writeUInt16BE(2048,s+32);
        chip[s+3]=chip[s]===2?34:19;
        if(!i){request='';last=0;}
    }
    if(v===4){
        chip[s+3]=23;
        if(chip.readUInt16BE(s+16)===21)supply(s,'220 Ready\r\n');
    }
    if(v===32){
        const p=chip.readUInt16BE(s+34),q=chip.readUInt16BE(s+36),data=Buffer.alloc((q-p)&65535);
        for(let j=0;j<data.length;j++)data[j]=chip[16384+i*2048+((p+j)&2047)];
        chip.writeUInt16BE(q,s+34);send(s,data);chip[s+2]|=16;
    }
    if(v===64){
        rx[i]=rx[i].subarray((chip.readUInt16BE(s+40)-chip.readUInt16BE(s+42))&65535);
        supply(s);
    }
}
function w5100(o,v){
    const write=v!==undefined;
    if(o===164){if(write)mr=v&127;return mr;}
    if(o===165){if(write)address=(address&255)|(v<<8);return address>>8;}
    if(o===166){if(write)address=(address&65280)|v;return address&255;}
    const a=address;if(mr&2)address=(address+1)&65535;
    if(write){
        if(a===1025||a===1281)command(a-1,v);
        else if(a===1026||a===1282)chip[a]&=~v;
        else chip[a]=v;
    }
    return chip[a]||0;
}
