"""Exercise the DOS catalog, ROM callbacks and video handoff on a private disk."""
import os,sys,subprocess,tempfile
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
from installbin import Volume
v=Volume(bytearray(Path(os.environ.get('BSD65_BOOT','265bsd-02716.po')).read_bytes()))
s=Path('tests/test-apple2js.cjs').read_text()
s=s.replace("const vm=new Proxy({},{get:()=>()=>false});", """
    let col80=false;
    const vm=new Proxy({_80col:v=>{col80=v;},is80Col:()=>col80},
                       {get:(target,key)=>target[key]||(()=>false)});
""")
s=s.replace('cpu.step();',r"""
    if(globalThis.media && media.has(cpu.read(0x43)) &&
       (cpu.getPC()===0x880||cpu.read(0x2ff)===0xb6)){
        const d=media.get(cpu.read(0x43)), op=cpu.read(0x42);
        if(globalThis.measure && (op===1||op===2))measure[op]++;
        const b=512*(cpu.read(0x46)+256*cpu.read(0x47));
        const a=cpu.read(0x44)+256*cpu.read(0x45);
        assert.ok(b+512<=d.length);
        if(op===1)for(let j=0;j<512;j++)cpu.write(a+j,d[b+j]);
        else if(op===2){
            // A controller may acknowledge writes without storing them.
            if(globalThis.faultVolume===d && cpu.read(a+4)===0xba && cpu.read(a+5)===57){
                globalThis.faultVolume=null;
            }else if(globalThis.dropWrite)globalThis.dropped++;
            else for(let j=0;j<512;j++)d[b+j]=cpu.read(a+j);
        }
        else assert.equal(op,7);
        if(cpu.getPC()===0x880){
            const old=[cpu.read(0x880),cpu.read(0x881)];
            cpu.write(0x880,0x18);cpu.write(0x881,0x60);
            cpu.step();cpu.step();
            cpu.write(0x880,old[0]);cpu.write(0x881,old[1]);
        }else{cpu.write(0x2fe,0);cpu.write(0x2ff,0);}
    }else cpu.step();
""")
s=s.replace("if(quick==='prodos'||process.env.TMP_TEST){","if(true){")
s=s.replace("await sp.setBinary(2,'prodos'", "globalThis.fixture=data;await sp.setBinary(2,'prodos'")
s=s.replace('function step(){',"""function step(){
    // Attribute each completed instruction to its starting PC. Sampling
    // occurs outside the guest, with no added 65C02 instructions.
    if(globalThis.mgame && mgame.i<6 && mmu.altzp){
        const pc=cpu.getPC();
        if(pc===0xd43c)console.log("ENDLINE",cpu.read(117)+256*cpu.read(118));
        if(pc>=0xb000 && pc<0xb900 && cpu.read(pc)===0xad &&
           cpu.read(pc+1)===0 && cpu.read(pc+2)===0xc0 && !keys.length && [14,120].includes(cpu.read(117)+256*cpu.read(118)) && ++mgame.n===100){
            const rows=[];
            for(let y=0;y<24;y++){
                const start=1024+128*(y&7)+40*(y>>3);
                rows.push(String.fromCharCode(...Array.from({length:40},(_,i)=>cpu.read(start+i)&127)).trimEnd());
            }
            const text=rows.join(" ").trim();
            const expected=["Press a key","FRONT YARD","NOTHING SPECIAL",
                            "GAME SAVED","ON THE PORCH","FRONT YARD"];
            assert.ok(text.includes(expected[mgame.i]),text);
            if(mgame.i===1 || mgame.i===5){
                const pic=require("fs").readFileSync(process.env.YARD);
                for(let j=0;j<8192;j++)
                    assert.equal(main.read(32+(j>>8),j&255),pic[j],"HGR byte "+j);
            }
            console.log("GAME",mgame.i,expected[mgame.i]);
            mgame.n=0;
            const key=mgame.actions[mgame.i++];
            keys.push(...Buffer.from(key||String.fromCharCode(3)));
        }
    }
    if(globalThis.prof){
        const p=prof,now=cpu.getCycles(),pc=cpu.getPC();
        p.cycles[p.last]+=now-p.when;
        p.when=now;
        if(pc===0xbc00&&!mmu.altzp)p.entries++;
        p.last=mmu.altzp?0:pc<0x8000?1:pc<0xb000?2:
            pc<0xb900?3:pc<0xba00?5:pc<0xc000?4:pc>=0xd040&&pc<0xd080?5:6;
    }
    // Observe the actual inverse space at the keyboard poll, in both
    // banks. The next command after PR#3 has not selected IN#3 yet.
    if(globalThis.checkCursor && mmu.altzp && cpu.getPC()>=0xb000 &&
       cpu.getPC()<0xb900 && cpu.read(cpu.getPC())===0xad &&
       cpu.read(cpu.getPC()+1)===0 && cpu.read(cpu.getPC()+2)===0xc0){
        const x=main.read(5,0x7b);
        const a=cpu.read(0x28)+256*cpu.read(0x29)+(x>>1);
        if((x%2?main:banks[0]).read(a>>8,a&255)===0x20)
            globalThis.cursorMask|=1<<(x%2);
    }
    if(process.env.EDIT_TEST && !col80 && mmu.altzp &&
       cpu.getPC()>=0xb000 && cpu.getPC()<0xb900 &&
       cpu.read(cpu.getPC())===0xad && cpu.read(cpu.getPC()+1)===0 &&
       cpu.read(cpu.getPC()+2)===0xc0 && keys[0]===13){
        const a=cpu.read(0x28)+256*cpu.read(0x29)+cpu.read(0x24);
        assert.equal(cpu.read(a),0x20,"missing cursor before Return");
        globalThis.cursorReturns=(globalThis.cursorReturns||0)+1;
    }
    if(globalThis.sample && mmu.altzp){
        if(cpu.getPC()===0xd7d5 && ++sample.count===150)keys.push(3);
        if(cpu.getPC()===0xfd0c){
            if(sample.keys.length)keys.push(sample.keys.shift());
            else{sample.asked=true;keys.push(3);}
        }
    }
    if(globalThis.demo && mmu.altzp){
        if(cpu.getPC()===0xd7d5){
            demo.lines++;
            if(demo.name==='RANDOM' && demo.lines===500)keys.push(3);
        }
        if(cpu.getPC()===0xfd0c && demo.last!==demo.lines){
            demo.keys++;demo.last=demo.lines;keys.push(65);
        }
    }
    if(globalThis.waitInput && mmu.altzp && cpu.getPC()===0xfd0c){
        globalThis.waitInput=false;keys.push(3);
    }
    if(globalThis.scripted && mmu.altzp && cpu.getPC()===0xd43c){
        let rows=[];
        for(let y=0;y<24;y++){
            const start=1024+128*(y&7)+40*(y>>3);
            rows.push(String.fromCharCode(...Array.from({length:40},(_,i)=>cpu.read(start+i)&127)).trimEnd());
        }
        const text=col80?screen():rows.join('\\n').trimEnd();
        const [cmd,want,columns]=scripted.shift();
        // A text conversion masks the inverse bit. Check raw screen RAM.
        if(process.env.EDIT_TEST&&!col80){
            for(let y=0;y<24;y++){
                const row=1024+128*(y&7)+40*(y>>3);
                for(let x=0;x<40;x++)
                    assert.notEqual(cpu.read(row+x),0x20,"stale 40-column cursor");
            }
        }
        if(globalThis.measure){
            console.log('PATCHCOST',nb,globalThis.recordDir,cpu.getCycles()-measure[0],
                measure[1],measure[2],diskReads-measure[3],diskWrites-measure[4]);
            if(globalThis.prof){
                console.log('PCPROFILE',nb,recordDir,prof.entries,prof.cycles.join(','));
                globalThis.prof=null;
            }
            globalThis.measure=null;
        }
        if(cmd==='RUN'&&globalThis.recordDir)
            globalThis.measure=[cpu.getCycles(),0,0,diskReads,diskWrites];
        if(globalThis.measure&&process.env.PATCH_PROFILE)
            globalThis.prof={when:cpu.getCycles(),cycles:Array(7).fill(0),last:0,entries:0};
        if(process.env.CASE_TEST){
            if(globalThis.timing){
                console.log('COST',nb,col80?80:40,timing.cmd,cpu.getCycles()-timing.start,
                    diskReads-timing.r,diskWrites-timing.w,timing.video);
                if(!process.env.BASELINE)assert.equal(timing.video,0);
            }
            globalThis.timing=/^(prefix|save|load|cat|run )/i.test(cmd)?
                {cmd,start:cpu.getCycles(),r:diskReads,w:diskWrites,video:0}:null;
        }
        console.log('WIDTH',col80,cpu.read(0x21),cpu.read(0x24),cpu.read(0x57b));
        if(columns){
            const vector=cpu.read(0x38)+256*cpu.read(0x39);
            if(!globalThis.plainKey)globalThis.plainKey=vector;
            if(['PR#3','IN#3'].includes(globalThis.previousCommand))assert.notEqual(vector,plainKey);
            if(['PR#0','IN#0'].includes(globalThis.previousCommand))assert.equal(vector,plainKey);
            if(globalThis.checkCursor){
                assert.equal(globalThis.cursorMask,3,"cursor missing on even or odd column");
                globalThis.checkCursor=false;
            }
            if(cmd==='IN#3'&&globalThis.previousCommand==='PR#3'){
                globalThis.cursorMask=0;
                globalThis.checkCursor=true;
            }
            globalThis.previousCommand=cmd;
            assert.equal(col80,columns===80);
            assert.equal(cpu.read(0x21),columns);
            if(columns===80){
                if(!globalThis.tick80)globalThis.tick80=irqCount;
                else if(process.env.MB_SLOT!=='0')assert.ok(irqCount>globalThis.tick80);
            }
        }
        console.log('PROMPT',cmd,JSON.stringify(text.slice(-92).replace(/\\x00/g," ")));
        if(process.env.SAVE_TEST && cmd==='NEW' && want)
            assert.ok(text.endsWith(want),text);
        if(want)assert.ok(text.includes(want),text);
        if(!cmd){globalThis.scripted=null;keys.push(3);}
        else keys.push(...Buffer.from(cmd+'\\r'));
    }
    if(globalThis.typeLine && mmu.altzp && cpu.getPC()===0xd43c){
        globalThis.typeLine=false;globalThis.quitAfterRun=true;
        keys.push(...Buffer.from('10 PRINT "DIRECT"\\rRUN\\r'));
    }
    if(globalThis.quitAfterRun && cpu.getPC()===0xd7d5 && cpu.read(0x76)!==255){
        globalThis.executed=true;
    }
    if(globalThis.executed && cpu.getPC()===0xd43c){
        globalThis.executed=globalThis.quitAfterRun=false;keys.push(3);
    }
    if(globalThis.watch && (watch.count===256||process.env.WIDTH) && !mmu.altzp &&
        cpu.getPC()===0x303)watch.dispatched=true;
    if(globalThis.watch && mmu.altzp && cpu.getPC()===0xd7d5){
        watch.count++;
        if(watch.count===256)watch.begin=[cpu.getCycles(),diskReads,diskWrites];
        if(watch.count===257){
            console.log("SLICE",watch.stop,cpu.getCycles()-watch.begin[0],diskReads-watch.begin[1],diskWrites-watch.begin[2]);
            if(process.env.CHECK_RAM && watch.stop===270 && nb>=16){
                assert.equal(diskReads,watch.begin[1]);
                assert.equal(diskWrites,watch.begin[2]);
            }
        }
        if(watch.count===1){
            watch.start=irqCount;
            assert.equal(bank,0);
            assert.ok(banks[0].read(0x68,0xfc));
            assert.equal(banks[0].read(0x68,0xfd),15);
        }
        if(watch.count===watch.stop)watch.tick=irqCount-watch.start;
        if(watch.count===watch.stop)keys.push(3);
        if(watch.graphics)watch.samples.push([cpu.read(0x2000),cpu.read(0x4000)]);
    }


""")
s=s.replace("if(quick==='bench'){","if(true){",1)
probe=r"""
    if(process.env.MYSTERY_TEST){
        await until('man mystery | head','Mystery House');
        globalThis.mgame={n:0,i:0,actions:[' ','LOOK\r','SAVE GAME\r','UP\r','RESTORE GAME\r']};
        await until('mystery','');
        console.log(screen().slice(-350));
        assert.equal(mgame.i,6);
        globalThis.mgame=null;
        await until('pwd','/');
        console.log('MYSTERY PASS');
        return null;
    }
    if(process.env.RESUME_TEST){
        // A live text overlay must unwind before a different ROM command,
        // a scheduler turn or a return through EXIT / Ctrl-C.
        async function session(lines,expected=''){
            globalThis.scripted=lines;
            await until('applesoft',expected);
            assert.equal(lines.length,0);
            globalThis.scripted=null;
        }
        await session([['PR#3'],['PRINT CHR$(4);"OPEN /home/TEST,L16"'],
            ['PRINT CHR$(4);"PREFIX /home"'],['PREFIX'],['NEW','/home'],
            ['PRINT CHR$(4);"OPEN /home/TEST"'],['EXIT']]);
        await session([['PRINT CHR$(4);"OPEN /home/TEST"'],['']], 'interrupted');
        await until('write /ram/test ALIVE','SAVED');
        await until('cat /ram/test','ALIVE');
        console.log('RESUME PASS');
        return null;
    }
    if(process.env.ARG_TEST){
        globalThis.scripted=[
            ['10 D$=CHR$(4):PRINT D$;"WRITE RESULT"'],
            ['20 PRINT "PREFIXOK":PRINT D$;"CLOSE"'],
            ['SAVE /home/RUNME'],['EXIT','SAVED']];
        await until('basic','');
        assert.equal(scripted.length,0);
        globalThis.scripted=null;
        await until('basic /HOME/runme','');
        await until('cat /home/RESULT','PREFIXOK');
        await until('pwd','/');
        assert.equal(screen().split('\n').at(-2),'/');
        console.log('ARG PASS');
        return null;
    }
    if(process.env.CLEAR_TEST){
        globalThis.scripted=[['10 PRINT "STILL";"HERE"'],['A=42:B$="ABC"'],
            ['CLEAR'],['PRINT "RESET=";A;LEN(B$)'],['RUN','RESET=00'],
            ['NEW','STILLHERE'],['PRINT "EMPTY=";PEEK(2049)+PEEK(2050)'],
            ['EXIT','EMPTY=0']];
        await until('applesoft','');
        assert.equal(scripted.length,0);
        console.log('CLEAR NEW PASS');
        return null;
    }
    if(process.env.EDIT_TEST){
        globalThis.scripted=[];
        for(const width of [40,80,40]){
            scripted.push([width===80?'PR#3':'PR#0'],
              ['\x08\x7f\x15PRINT 12X\x083'],
              ['PRINT 4Z\x7f5','123'],
              ['PRINT 67\x08\x15','45'],
              ['PRINT 8\x0b\x0a9','67'],
              ['NEW','89'],
              ['REM '+'X'.repeat(34)],
              ['REM '+'Y'.repeat(35)]);
        }
        scripted.push(['EXIT']);
        await until('applesoft','');
        assert.equal(scripted.length,0);
        assert.ok(globalThis.cursorReturns>=12,'40-column cursor checks');
        console.log('EDIT PASS');
        return null;
    }
    if(process.env.SYSTEM_TEST){
        await until('date 202302291234.56','usage: date');
        await until('date 202402291234.05','2024-02-29 12:34:05 UTC');
        await until('date','2024-02-29 12:34:');
        assert.match(screen().split('\n').at(-2),/^2024-02-29 12:34:/);
        await until('write /home/dated ALPHABET','SAVED');
        await until('ls -l /home/dated','2024-02-29 12:34');
        await until('strings -t x /home/dated','0 ALPHABET');
        await until('strings -f -n 8 /home/dated','/home/dated: ALPHABET');
        await until('echo PIPELINE | strings','PIPELINE');
        assert.equal(screen().split('\n').at(-2),'PIPELINE');
        await until('strings /bin/date | grep unavailable','clock unavailable');
        await until('date -s 122523582030.00','2030-12-25 23:58:00 UTC');
        await until('date 1300','2030-12-25 13:00:00 UTC');
        await until('date +%s','1924434');
        await until('write /home/dated CHANGED','SAVED');
        await until('ls -l /home/dated','2030-12-25 13:00');
        await until('uptime','up');
        console.log('SYSTEM PASS',process.env.BANKS,model,mb);
        return null;
    }
    globalThis.media=new Map();
    Buffer.from('BSD6').forEach((b,i)=>cpu.write(0x8a0+i,b));
    const disk=Buffer.alloc(143360);
    const sec=(t,n)=>disk.subarray((16*t+(!n||n===15? n:15-n))*256);
    const vt=sec(17,0),cat=sec(17,15);
    vt.set([17,15],1);vt[39]=122;vt.set([35,16,0,1],52);
    function file(i,name,type,bytes){
        const page=sec(17,15-Math.floor(i/7));
        const a=11+35*(i%7);
        page.set([18,i,type],a);
        page.set([...name.padEnd(30)].map(c=>c.charCodeAt(0)|128),a+3);
        const payload=type?[bytes.length&255,bytes.length>>8,...bytes]:bytes;
        for(let pos=0;pos<payload.length;pos+=256){
            const sector=i+(pos>>8);
            sec(18,i).set([19,sector],12+2*(pos>>8));
            sec(19,sector).set(payload.slice(pos,pos+256));
        }
    }
    const prog=[0,0,10,0,0xba,34,79,75,34,0,0,0];
    prog[0]=11;prog[1]=8;
    file(0,'HELLO',2,prog);file(1,'NOTES',0,[194,211,196,141]);
    file(2,'LOOP',2,[9,8,10,0,0xab,49,48,0,0,0]);
    file(3,'OLD',1,[1,2,3]);
    function program(body){
        return [6+body.length,8,10,0,...body,0,0,0];
    }
    file(4,'VIDEO',2,program([0x91,58,0xb9,...Buffer.from('8192,42'),58,
                             0x90,58,0xb9,...Buffer.from('16384,99'),58,0x89]));
    file(5,'BAD',2,program([0xb9,...Buffer.from('49155,1')]));
    file(6,'INPUT',2,program([0x84,65]));
    cat.set([17,14],1);sec(17,14).set([17,13],1);
    // Cross both 256-byte sector and 512-byte VFS boundaries.
    const large=[];
    function line(n,body){
        const next=0x801+large.length+5+body.length;
        large.push(next&255,next>>8,n,0,...body,0);
    }
    for(let i=1;i<=5;i++)line(i,[0xb2,...Buffer.alloc(173,65)]);
    line(6,[0xba,34,...Buffer.from("BOUNDARY"),34]);
    file(7,'MULTI',130,[...large,0,0]);
    const original=Buffer.from(disk);
    // A flat DOS-order disk with the usual descending catalog links.
    const raw=Buffer.alloc(disk.length);
    for(let t=0;t<35;t++)for(let n=0;n<16;n++)
        sec(t,n).copy(raw,(t*16+n)*256,0,256);
    raw.set([17,14],287*256+1);
    raw.set([17,13],286*256+1);
    cpu.write(0x2c8+11,254);
    media.set(75,raw);
    fixture[1024+43+16]=252;fixture[1024+43+21]=prog.length;
    fixture.set(prog,7*512);
    media.set(cpu.read(0x883)|128,disk);
    media.set(cpu.read(0x883)|1,fixture);
    cpu.write(0x2b6,24);cpu.write(0x2b7,1);cpu.write(0x2b8,64);
    if(process.env.CASE_TEST){
        // Count all writes to both visible text halves while the guest
        // has given up its zero page, including transient corruption.
        for(const mem of [main,banks[0]]){
            const put=mem.write.bind(mem);
            mem.write=(p,o,v)=>{
                if(globalThis.timing&&!mmu.altzp&&p>=4&&p<8)timing.video++;
                put(p,o,v);
            };
        }
        const cmds=[];
        for(const cols of [40,80]){
            cmds.push(['PR#'+(cols===80?'3':'0')],['10 PRINT 123+456'],
                ['PREFIX /home'],['SAVE EXAMPLE'],['CAT'],['LOAD EXAMPLE'],
                ['RUN EXAMPLE'],['NEW','579']);
            if(!process.env.BASELINE)cmds.push(['pReFiX /HoMe'],['lOaD eXaMpLe'],
                ['rUn'],['20 PRINT 555+55','579'],['saVe example'],
                ['NeW','SAVED'],['RuN /HOME/Example'],['caTaLog','610']);
        }
        if(process.env.POOL_TEST){
            cmds.push(['10 PRINT 123+456'],['save /TMP/TeSt'],['NEW','SAVED'],
                ['run /tmp/test'],['SAVE /RAM/TeSt','579'],['NEW','SAVED'],
                ['loAd /ram/TEST'],['Run'],['exIt','579']);
        }else cmds.push(['exIt']);
        globalThis.scripted=cmds;
        await until('applesoft','');
        assert.equal(cmds.length,0);
        globalThis.scripted=null;
        globalThis.timing=null;
        await until('ls /home','EXAMPLE');
        if(!process.env.BASELINE){
            assert.ok(!screen().split('# ls /home').at(-1).includes('example'));
            await until('applesoft /HOME/example','610');
        }
        console.log('CASE PASS',nb);
        return null;
    }
    if(process.env.FAULT_TEST){
        const v7=Buffer.alloc(280*512);
        media.set(cpu.read(0x883)|2,v7);
        cpu.write(0x2ba,24);cpu.write(0x2bb,1);
        await until('newfs -F /dev/hd4','NEWFS OK');
        await until('mount -t v7 -o rw /dev/hd4 /home','/home  rw');
        const session=async commands=>{
            globalThis.scripted=commands;
            await until('applesoft','');
            assert.equal(commands.length,0);
            globalThis.scripted=null;
        };
        await session([['10 PRINT 123+456'],['SAVE /home/TEST'],['SAVE /ROOTTEST','SAVED'],
            ['10 PRINT 321+123','SAVED'],['SAVE /ROOTTEST'],['NEW','SAVED'],
            ['RUN /ROOTTEST'],['EXIT','444']]);
        const free=v7.readUInt16LE(932);
        // Leave enough blocks for the first sector but not the second.
        v7.writeUInt16LE(4,932);
        await session([['LOAD /usr/local/applesoft/COLORS.BAS'],['SAVE /home/TEST'],
            ['NEW','?SAVE ERROR'],['RUN /home/TEST'],['EXIT','579']]);
        assert.equal(v7.readUInt16LE(932),4);
        v7.writeUInt16LE(free,932);
        await until('ls -la /home','TEST');
        assert.ok(!screen().split('# ls -la /home').at(-1).includes('.bas.tmp'));
        globalThis.faultVolume=v7;
        await session([['10 PRINT 999'],['SAVE /home/TEST'],['NEW','?SAVE ERROR'],
            ['RUN /home/TEST'],['EXIT','579']]);
        assert.equal(globalThis.faultVolume,null);
        // Verification failure locks this mount. The staging inode may
        // remain, since even unlink must stop once the disk is read-only.
        await until('mount','/home  ro');
        console.log('V7 atomic replacement, out-of-space and dropped write OK');
        return null;
    }
    // The high record starts beyond a sector boundary. Changing a lower record
    // must not truncate it. Reopen after reboot with the same record size.
    async function records(dir,reload){
        const lines=[['PREFIX '+dir],['10 D$=CHR$(4):PRINT D$;"OPEN DATAFILE,L128"']];
        if(!reload)lines.push(
            ['20 PRINT D$;"WRITE DATAFILE,R4":PRINT "FIFTH"'],
            ['30 PRINT D$;"WRITE DATAFILE,R0":PRINT "FIRST"'],
            ['40 PRINT D$;"WRITE DATAFILE,R2":PRINT "THIRD"'],
            ['50 PRINT D$;"POSITION DATAFILE,R2"'],
            ['60 PRINT D$;"WRITE DATAFILE":PRINT "NEW"']);
        lines.push(['70 PRINT D$;"READ DATAFILE,R4":INPUT A$'],
            ['80 PRINT D$;"READ DATAFILE,R0":INPUT B$'],
            ['90 PRINT D$;"POSITION DATAFILE,R2"'],
            ['100 PRINT D$;"READ DATAFILE":INPUT C$'],
            ['110 PRINT D$;"CLOSE":PRINT "REC=";A$;B$;C$'],
            ['RUN'],['EXIT',reload?'REC=FIFTHFIRSTMID':'REC=FIFTHFIRSTNEW']);
        globalThis.scripted=lines;
        await until('applesoft','');
        assert.equal(lines.length,0);
        globalThis.scripted=null;
        if(!reload){
            globalThis.scripted=[['PREFIX '+dir],
                ['10 D$=CHR$(4):PRINT D$;"OPEN DATAFILE,L128"'],
                ['20 PRINT D$;"WRITE DATAFILE,R2":PRINT "MID"'],
                ['30 PRINT D$;"CLOSE"'],['RUN'],['EXIT']];
            if(process.env.PATCH_PROFILE)scripted.splice(-1,0,['RUN']);
            globalThis.recordDir=dir;
            await until('applesoft','');
            globalThis.recordDir=null;
            assert.equal(scripted.length,0);
        }
        console.log('RECORDS PASS',dir,!!reload);
    }
    if(process.env.RECORD_TEST){
        await records('/home',false);
        globalThis.scripted=[
            ['10 D$=CHR$(4):PRINT D$;"WRITE /home/SEQ"'],
            ['20 PRINT "SKIP":PRINT "KEEP":PRINT D$;"CLOSE"'],
            ['30 PRINT D$;"OPEN /home/SEQ"'],
            ['40 PRINT D$;"POSITION /home/SEQ,R1"'],
            ['50 PRINT D$;"READ /home/SEQ":INPUT A$'],
            ['60 PRINT D$;"CLOSE":PRINT "LINE=";A$'],
            ['RUN'],['EXIT','LINE=KEEP']];
        await until('applesoft','');
        assert.equal(scripted.length,0);
        globalThis.scripted=[
            ['PRINT CHR$(4);"OPEN /home/BOUND,L0"'],
            ['PRINT CHR$(4);"OPEN /home/BOUND,L4"','?BAD OPTION'],
            ['PRINT CHR$(4);"READ /home/BOUND,R65535"'],
            ['10 D$=CHR$(4):PRINT D$;"WRITE /home/BOUND,R1"','?RECORD RANGE'],
            ['20 PRINT "LONG":PRINT D$;"CLOSE"'],
            ['RUN'],['EXIT','?RECORD OVERFLOW']];
        await until('applesoft','');
        assert.equal(scripted.length,0);
        console.log('POSITION PASS');
        return null;
    }
    async function foreignText(dir,second,mediaImage){
        const bitmap=()=>dir==='/pro'?mediaImage.subarray(3072,3080):
            mediaImage.subarray(272*256+56,273*256);
        const session=async lines=>{
            globalThis.scripted=[['PREFIX '+dir],...lines];
            await until('applesoft','');
            assert.equal(scripted.length,0);
            globalThis.scripted=null;
        };
        if(!second){
            fs.writeFileSync('empty.map',bitmap());
            // Cross the 80-byte buffer and both native allocation units.
            await session([
                ['10 D$=CHR$(4):PRINT D$;"WRITE log"'],
                ['20 FOR I=1 TO 9:PRINT "'+'A'.repeat(60)+'":NEXT I'],
                ['30 PRINT D$;"CLOSE":PRINT D$;"READ LOG"'],
                ['40 FOR I=1 TO 9:INPUT A$:NEXT I'],
                ['50 PRINT D$;"CLOSE":PRINT "SIZE=";LEN(A$)'],
                ['RUN'],['EXIT','SIZE=60']]);
            await session([
                ['10 D$=CHR$(4):PRINT D$;"OPEN log"'],
                ['20 PRINT D$;"WRITE LOG":PRINT "ALPHA":PRINT D$;"CLOSE"'],
                ['30 PRINT D$;"APPEND Log":PRINT "BETA":PRINT D$;"CLOSE"'],
                ['40 PRINT D$;"RENAME LOG,Diary"'],
                ['RUN'],['CAT'],['EXIT','DIARY']]);
        }
        await session([
            ['10 D$=CHR$(4):PRINT D$;"READ diary"'],
            ['20 INPUT A$:INPUT B$:PRINT D$;"CLOSE"'],
            ['30 PRINT "LOG=";A$;B$'],
            ['RUN'],['EXIT','LOG=ALPHABETA']]);
        if(second){
            await session([['PRINT CHR$(4);"RENAME DIARY,PIC"'],
                ['PRINT CHR$(4);"DELETE PIC"','?FILE EXISTS'],
                ['EXIT','?TEXT I/O ERROR']]);
            await session([['PRINT CHR$(4);"DELETE DIARY"'],['CAT'],
                ['PRINT CHR$(4);"OPEN PIC"'],['PRINT CHR$(4);"CLOSE"'],
                ['PRINT CHR$(4);"READ DIARY"'],['EXIT','?FILE NOT FOUND']]);
        }
        if(second){
            await records(dir,true);
            // Change bytes 511..512 in one flush. The suffix at 513 survives.
            await session([
                ['10 D$=CHR$(4):PRINT D$;"OPEN DATAFILE,L511"'],
                ['20 PRINT D$;"WRITE DATAFILE,R1":PRINT "XY";'],
                ['30 PRINT D$;"CLOSE":PRINT D$;"OPEN DATAFILE,L128"'],
                ['40 PRINT D$;"READ DATAFILE,R4":INPUT A$'],
                ['50 PRINT D$;"CLOSE":PRINT "SPLIT=";A$'],
                ['RUN'],['EXIT','SPLIT=YIFTH']]);
            await session([['PRINT CHR$(4);"DELETE DATAFILE"'],['EXIT']]);
        }
        if(second)assert.deepEqual(bitmap(),fs.readFileSync('empty.map'));
        if(dir==='/pro'){
            const entry=1024+43+2*39;
            assert.equal(mediaImage.readUInt16LE(1024+37),second?2:3);
            if(!second){
                assert.equal(mediaImage[entry+16],4);
                const start=mediaImage.readUInt16LE(entry+17)*512;
                assert.equal(mediaImage.readUIntLE(entry+21,3),11);
                assert.equal(mediaImage.toString('ascii',start,start+11),'ALPHA\rBETA\r');
            }
        }
        if(!second)await records(dir,false);
        console.log('NATIVE TEXT OK',dir,second);
    }
    if(process.env.DOS_TEST){
        const second=process.env.RELOAD;
        const flat=process.env.FLAT==='1';
        const image=flat?raw:disk;
        const device=flat?'/dev/fds6d2':'/dev/hd2';
        if(second)fs.readFileSync('dos.po').copy(image);
        else{
            // Leave all reserved and fixture tracks allocated.
            for(let t=20;t<35;t++)image.writeUInt16LE(65535,272*256+56+4*t);
            await until('mkdir /dos','');
        }
        await until('mount -t dos33 -o rw '+device+' /dos','DOS 3.3 RW');
        await until('mount','/dos   rw');
        if(!second){
            await until('write /dos/TEXT FIRST','SAVED');
            await until('append /dos/TEXT SECOND','SAVED');
            await until('cp /etc/motd /dos/BINARY','SAVED');
        }
        await until('cat /dos/TEXT','FIRST\nSECOND');
        await until('cat /dos/BINARY','Welcome to 2.65BSD');
        const cmds=[['PRINT CHR$(4);"PREFIX /dos"'],
            ['10 D$=CHR$(4):PRINT D$;"READ TEXT"'],
            ['20 INPUT A$:INPUT B$:PRINT D$;"CLOSE":PRINT "DOS=";A$;B$'],
            ['RUN'],['NEW','DOS=FIRSTSECOND']];
        if(!second)cmds.push(['POKE 8192,71:POKE 9215,89'],['BSAVE PIC,A8192,L1024']);
        cmds.push(['BLOAD PIC,A16384'],['PRINT "BINARY=";PEEK(16384);PEEK(17407)'],
                  ['NEW','BINARY=7189']);
        if(!second){
            cmds.push(['10 PRINT 123+456'],['PRINT CHR$(4);"SAVE EXAMPLE"'],['NEW','SAVED'],
                ['LOAD /usr/local/applesoft/COLORS.BAS'],['5 PRINT 123+456:END'],
                ['SAVE EXAMPLE'],['NEW','SAVED'],['SAVE MULTI'],['LOAD EXAMPLE','?SAVE ERROR']);
        }else cmds.push(['PRINT CHR$(4);"LOAD EXAMPLE"']);
        cmds.push(['RUN'],['NEW','579'],['PRINT CHR$(4);"RUN EXAMPLE"'],['EXIT','579']);
        globalThis.scripted=cmds;
        await until('applesoft','');
        assert.equal(cmds.length,0);
        globalThis.scripted=null;
        await foreignText('/dos',second,image);
        await until('file /dos/EXAMPLE','Applesoft BASIC');
        await until('umount /dos','unmounted');
        if(!second){
            fs.writeFileSync('dos.po',image);
            fs.writeFileSync('next.po',Buffer.from((await sp.getBinary(1)).data));
        }
        console.log('DOS OK',flat,second?'cold boot':'first boot');
        return null;
    }
    if(process.env.GAMES_TEST){
        const programs=['BENCH','CLOCK','HANOI','HANOI2','HEXAPAWN','LIFE',
            'LUNAR','MANDEL','MAZE','PRIME','QUEENS','SIERPINSKI','SORT','SPIRO','STARS'];
        const inputs={BENCH:'A',CLOCK:'1,2\r',HANOI:'3A',HANOI2:'1312',
                      HEXAPAWN:'A7,4\r',LUNAR:'0\r'.repeat(12)};
        for(const name of programs){
            if(process.env.ONLY&&!process.env.ONLY.split(',').includes(name))continue;
            globalThis.sample={name,count:0,keys:Array.from(Buffer.from(inputs[name]||''))};
            const cmd='applesoft /usr/local/applesoft/'+name.toLowerCase()+'.bas';
            await until(cmd,'');
            const out=screen().split('# '+cmd).at(-1);
            console.log('SMOKE',name,sample.count,out.slice(-72));
            assert.ok(sample.count>=100||sample.asked,name+' stopped early: '+out);
            assert.ok(!/SYNTAX ERROR|ILLEGAL QUANTITY|UNDEF.D STATEMENT/.test(out),out);
            globalThis.sample=null;
        }
        console.log('PROGRAMS PASS',nb);
        return null;
    }
    if(process.env.SHELL_CASE){
        for(const shell of ['sh','bash']){
            if(shell==='bash')await until('bash','bash$');
            await until('LS','LS: not found');
            await until('/BIN/ls','/BIN/ls: not found');
            await until('ls /usr/local/applesoft','CURVE.BAS');
            await until('write /tmp/Mixed UPPER','SAVED');
            await until('write /tmp/mixed lower','SAVED');
            await until('cat /tmp/Mixed','UPPER');
            await until('cat /tmp/mixed','lower');
            if(shell==='bash')await until('exit','');
        }
        console.log('SHELL CASE PASS');
        return null;
    }
    if(process.env.TEXT_TEST){
        const cmds=[
          ['10 D$=CHR$(4):PRINT D$;"OPEN /home/Note"'],
          ['20 PRINT D$;"WRITE /home/note"'],
          ['30 PRINT "HELLO":PRINT 123'],
          ['40 PRINT D$;"CLOSE /HOME/NOTE"'],
          ['50 PRINT D$;"APPEND /home/note":PRINT "END"'],
          ['60 PRINT D$;"CLOSE"'],
          ['70 PRINT D$;"RENAME /home/note,/home/NEW"'],
          ['80 PRINT D$;"READ /home/new"'],
          ['90 INPUT A$:INPUT N:GET B$'],
          ['100 PRINT D$;"CLOSE"'],
          ['110 PRINT "CHECK=";A$;N;B$'],
          ['RUN'],['EXIT','CHECK=HELLO123E']];
        globalThis.scripted=cmds;
        await until('applesoft','');
        assert.equal(cmds.length,0);
        globalThis.scripted=null;
        await until('cat /home/NEW','HELLO\n123\nEND');
        const session=async lines=>{
            globalThis.scripted=lines;
            await until('applesoft','');
            assert.equal(lines.length,0);
            globalThis.scripted=null;
        };
        // Restart with a fresh interpreter, then read across several 80-byte
        // boundaries and resume a cursor after selecting another channel.
        await session([
          ['PR#3'],['10 D$=CHR$(4):PRINT D$;"PREFIX /tmp"'],
          ['20 PRINT D$;"WRITE LONG":FOR I=1 TO 120'],
          ['30 PRINT "ROW";I:NEXT I:PRINT D$;"CLOSE"'],
          ['40 PRINT D$;"READ LONG":FOR I=1 TO 120:INPUT A$:NEXT I'],
          ['50 PRINT D$;"READ /home/NEW":GET B$'],
          ['60 PRINT D$;"READ LONG":PRINT D$;"READ /home/NEW":GET C$'],
          ['70 PRINT D$;"CLOSE":PRINT "LAST=";A$;B$;C$'],
          ['RUN'],['EXIT','LAST=ROW120HE']]);
        await session([
          ['10 D$=CHR$(4):PRINT D$;"WRITE /ram/abc"'],
          ['20 PRINT "X";:PRINT D$;"CLOSE":ONERR GOTO 80'],
          ['30 PRINT D$;"READ /ram/abc":GET A$:GET B$'],
          ['40 END'],['80 PRINT "EOF=";PEEK(222);A$'],
          ['RUN'],['EXIT','EOF=5X']]);
        await session([
          ['PRINT CHR$(4);"OPEN /home/NEW"'],
          ['PRINT CHR$(4);"DELETE /home/new"'],
          ['PRINT CHR$(4);"CLOSE"','?FILE BUSY'],
          ['PRINT CHR$(4);"RENAME /home/NEW,/etc/motd"'],
          ['PRINT CHR$(4);"DELETE /home/new"','?FILE EXISTS'],
          ['PRINT CHR$(4);"READ /home/NEW"'],
          ['EXIT','?FILE NOT FOUND']]);
        await session([
          ['10 ONERR GOTO 50'],['20 PRINT CHR$(4);"READ /home/NEW"'],
          ['30 END'],['50 PRINT "MISSING=";PEEK(222)'],
          ['RUN'],['EXIT','MISSING=6']]);
        await session([
          ['10 D$=CHR$(4):FOR I=1 TO 5:PRINT D$;"OPEN /tmp/F";I:NEXT I'],
          ['20 PRINT D$;"CLOSE":PRINT "CLOSED"'],
          ['RUN'],['NEW','?TOO MANY FILES'],
          ['10 PRINT CHR$(4);"WRITE /tmp/LONG":PRINT "SHORT"'],
          ['RUN'],['EXIT']]);
        await until('cat /tmp/LONG','SHORT');
        assert.ok(!screen().split('cat /tmp/LONG').at(-1).includes('ROW'));
        await until('cat /home/NEW','NO FILE');
        await until('fsck','FSCK OK');
        console.log('TEXT PASS',nb);
        return null;
    }
    if(process.env.CTRL_TEST){
        // Program replacement must discard the suspended PRINT and GOSUB.
        const cmds=[
          ['10 PRINT "TARGET=";6*7'],['SAVE /home/DST'],['NEW','SAVED'],
          ['10 D$=CHR$(4):PRINT D$;"pReFiX /HOME"'],
          ['20 PRINT D$;"PREFIX":PRINT D$;"SAVE SELF"'],
          ['30 PRINT D$;"CAT":PRINT D$;"CATALOG /home"'],
          ['40 PRINT D$;"LOAD missing":PRINT "CONT=";7*7'],
          ['RUN'],['PRINT CHR$(4);"PREFIX"','CONT=49'],
          ['NEW','/home'],['PRINT CHR$(4);"CAT"'],['NEW','SELF'],
          ['10 GOSUB 100:PRINT "WRONG":END'],
          ['100 PRINT CHR$(4);"LOAD dst":RETURN'],['RUN'],
          ['LIST'],['RUN','TARGET='],['NEW','TARGET=42'],
          ['PR#3'],['10 GOSUB 100:PRINT "WRONG":END'],
          ['100 PRINT CHR$(4);"RUN DST":RETURN'],['RUN'],
          ['PRINT CHR$(4);"RUN"','TARGET=42'],
          ['PRINT CHR$(4);"CATALOG /bin"','TARGET=42'],
          ['PR#0','bash-1.14.7'],['PRINT CHR$(4);"RUN SELF"'],
          ['PRINT CHR$(4);"PREFIX"','?FILE NOT FOUND\nCONT=49'],
          ['NEW','/home'],['10 PRINT CHR$(4);"RUN /home/DST"'],
          ['20 PRINT "STALE FRAME"'],['SAVE CHAIN'],['EXIT','SAVED']];
        globalThis.scripted=cmds;
        await until('applesoft','');
        assert.equal(cmds.length,0);
        globalThis.scripted=null;
        await until('applesoft /home/CHAIN','TARGET=42');
        assert.ok(!screen().split('# applesoft /home/CHAIN').at(-1).includes('STALE FRAME'));
        console.log('CTRL-D PASS',nb);
        return null;
    }
    if(process.env.SCREEN_TEST){
        await until("mkdir /IMG","");
        await until("write /IMG/ROOM1 ABCDE","SAVED");
        const cmds=[
          ['10 R=1:POKE 8192,42:GOSUB 1000:PRINT "PIXEL=";PEEK(8192):END'],
          ['1000 REM AFFICHAGE DE LA PIECE'],['1010 D$ = CHR$(4)'],
          ['1020 PRINT D$;"BLOAD IMG/ROOM";R;",A$2000"'],['1030 RETURN'],
          ['RUN'],['NEW','PIXEL=65'],
          ['10 POKE 8192,77:POKE 16383,88'],
          ['20 PRINT CHR$(4);"BSAVE /IMG/FULL,A$2000,L$2000"'],
          ['30 PRINT CHR$(4);"BLOAD /img/full,A$4000"'],
          ['40 PRINT "ENDS=";PEEK(16384);",";PEEK(24575)'],
          ['RUN'],['NEW','ENDS=77,88'],
          ['PR#3'],['POKE 8702,22:POKE 8703,33:POKE 8704,44'],
          ['bsave /tmp/odd,a8703,l2'],['POKE 8703,0:POKE 8704,0'],
          ['bload /tmp/odd,a$21ff'],['PRINT "ODD=";PEEK(8702);PEEK(8703);PEEK(8704)'],
          ['BSAVE /ram/text,A$400,L1024,B1','ODD=223344'],
          ['BLOAD /ram/text,A$400,B1'],
          ['PRINT CHR$(4);"BLOAD /IMG/ROOM1,A$4000"'],
          ['PRINT "WIDE=";PEEK(16384)'],['PR#0','WIDE=65'],
          ['POKE 1079,123'],['BSAVE /ram/lo,A1079,L1'],['POKE 1079,0'],
          ['BLOAD /ram/lo,A1079'],['PRINT "LO=";PEEK(1079)'],['NEW','LO=123']];
        for(const arg of ['A$3FF,L2','A$7FF,L2','A$C00,L1','A$1FFF,L2',
            'A$5FFF,L2','A$6000,L1','A$C000,L1','A$FFFF,L2','A$10400,L1',
            'A$400,L65536','A$400,L0','A$400,B2,L1','A$400,A$400,L1']){
            cmds.push(['BSAVE /tmp/bad,'+arg],['NEW','?SCREEN I/O ERROR']);
        }
        cmds.push(['BLOAD /IMG/ROOM1,A$5fff'],['NEW','?SCREEN I/O ERROR'],
                  ['BLOAD /IMG/ROOM1,A$801'],['EXIT','?SCREEN I/O ERROR']);
        globalThis.scripted=cmds;
        await until('applesoft','');
        assert.equal(cmds.length,0);
        console.log('SCREEN PASS',nb);
        return null;
    }
    if(process.env.DEMOS){
        for(const [name,waits,minLines] of [['RANDOM',0,500],['CURVE',0,300],
                                           ['COLORS',2,800],['HGR2',2,1200]]){
            globalThis.demo={name,lines:0,keys:0,last:0};
            const path='/usr/local/applesoft/'+name+'.BAS';
            await until('applesoft '+path,name==='RANDOM'?'interrupted':'');
            console.log('DEMO',demo,screen().split('# applesoft '+path).at(-1).slice(-120));
            assert.ok(demo.lines>=minLines);
            assert.equal(demo.keys,waits);
            globalThis.demo=null;
        }
        return null;
    }
    if(process.env.SAVE_TEST){
        const second=process.env.RELOAD;
        const pro=second?fs.readFileSync('pro.po'):Buffer.alloc(64*512);
        if(!second){
            pro.set([0xf4,...Buffer.from('TEST')],1028);
            pro.set([0xc3,39,13,0,0,6,0,64,0],1024+34);
            pro.fill(255,3073,3080);
        }
        media.set(cpu.read(0x883)|1,pro);
        const v7=second?fs.readFileSync('home.po'):Buffer.alloc(280*512);
        media.set(cpu.read(0x883)|2,v7);
        cpu.write(0x2ba,24);cpu.write(0x2bb,1);
        if(!second){
            await until('newfs -F /dev/hd4','NEWFS OK');
            await until('mkdir /pro','');
        }
        await until('mount -t v7 -o rw /dev/hd4 /home','/home  rw');
        await until('mount -t prodos -o rw /dev/hd3 /pro','/pro RW');
        const cmds=[['PR#3','COPY AND TRAP FROM ROM'],['SAVE /bin/ls'],['PR#0','?SAVE ERROR']];
        if(!second)cmds.push(
            ['10 D$=CHR$(4):PRINT D$;"WRITE /home/TEXT"'],
            ['20 PRINT "PERSIST":PRINT D$;"CLOSE"'],
            ['30 PRINT D$;"RENAME /home/TEXT,/home/SAVED"'],
            ['RUN'],['NEW']);
        cmds.push(['10 D$=CHR$(4):PRINT D$;"READ /home/SAVED"'],
                  ['20 INPUT A$:PRINT D$;"CLOSE":PRINT "DATA=";A$'],
                  ['RUN'],['NEW','DATA=PERSIST']);
        for(const [dir,name] of [['/home','DEMO'],['/pro','HELLO']]){
            cmds.push(['PRINT CHR$(4);"PREFIX '+dir+'"'],['NEW']);
        if(!second)cmds.push(['POKE 8192,71:POKE 9215,89'],['BSAVE PIC,A8192,L1024']);
        cmds.push(['BLOAD PIC,A16384'],['PRINT "BINARY=";PEEK(16384);PEEK(17407)'],
                  ['NEW','BINARY=7189']);
            if(!second){
                cmds.push(['10 PRINT 123+456'],['PRINT CHR$(4);"SAVE '+name+'"'],['20 PRINT 600+77','SAVED']);
                for(let i=3;i<11;i++)cmds.push([i*10+' REM '+'B'.repeat(67)]);
                cmds.push(['110 PRINT 1000+'+(name==='DEMO'?111:222)],['SAVE "'+name+'"'],['NEW','SAVED']);
            }
            const result=name==='DEMO'?'1111':'1222';
            cmds.push(['PRINT CHR$(4);"LOAD '+name+'"'],['RUN'],['NEW',result],
                      ['PRINT CHR$(4);"RUN '+name+'"'],['NEW',result]);
        }
        cmds.push(['EXIT']);
        globalThis.scripted=cmds;
        await until('applesoft','');
        console.log(screen());
        assert.equal(cmds.length,0);
        globalThis.scripted=null;
        await foreignText('/pro',second,pro);
        await until('file /pro/HELLO','Applesoft BASIC');
        // The first entry is now PIC (BIN), followed by HELLO (BAS).
        assert.equal(pro[1024+43+16],6);
        assert.equal(pro.readUInt16LE(1024+43+31),8192);
        assert.equal(pro.readUInt16LE(1024+43+21),1024);
        const bas=1024+43+39;
        assert.equal(pro[bas+16],252);
        assert.equal(pro.readUInt16LE(bas+31),0x801);
        // The last link points exactly two bytes before EOF, even after NEW.
        const index=pro.readUInt16LE(bas+17)*512;
        const eof=pro.readUInt16LE(bas+21);
        const body=Buffer.concat([0,1].map(i=>pro.subarray(pro[index+i]*512,(pro[index+i]+1)*512)));
        let pos=0;
        while(body.readUInt16LE(pos)){
            const next=body.readUInt16LE(pos)-0x801;
            assert.ok(next>pos && next<eof);
            pos=next;
        }
        assert.equal(pos+2,eof);
        await until('umount /home','unmounted');
        await until('umount /pro','unmounted');
        if(!second){
            fs.writeFileSync('home.po',v7);
            fs.writeFileSync('pro.po',pro);
            fs.writeFileSync('next.po',Buffer.from((await sp.getBinary(1)).data));
        }
        console.log('SAVE roundtrip OK',second?'cold boot':'first boot');
        return null;
    }
    await until('mkdir /dos','');
    await until('mount -t dos33 /dev/hd2 /dos','DOS 3.3 RO');
    await until('ls -la /dos','HELLO');
    await until('df -hi /dos','140.0KiB');
    await until('cd /dos','');
    await until('cat NOTES','BSD');
    await until('cd /','');
    await until('write /dos/NOTES X','');
    assert.ok(!screen().split('write /dos/NOTES X').at(-1).includes('SAVED'));
    await until('cat /dos/NOTES','BSD');
    await until('file /dos/HELLO','Applesoft BASIC');
    await until('file /dos/OLD','Integer BASIC');
    await until('mkdir /pro','');
    await until('mount -t prodos /dev/hd3 /pro','/pro');
    await until('file /pro/HELLO','/pro/HELLO: Applesoft BASIC');
    console.log(screen());
    await until('mkdir /fd','');
    await until('mount -t dos33 /dev/fds6d2 /fd','DOS 3.3 RO');
    await until('cat /fd/NOTES','BSD');
    await until('umount /fd','unmounted');
    raw.set([17,15],285*256+1);
    await until('mount -t dos33 /dev/fds6d2 /fd','invalid disk');
    await until('video','video: free');
    await until('write /ram/test ALIVE','SAVED');
    const run=async(path,expected,stop=0,graphics=false)=>{
        globalThis.watch={count:0,stop,graphics,samples:[],tick:0};
        const before=irqCount, start=cpu.getCycles(),rd=diskReads,wr=diskWrites;
        await until('applesoft '+path,expected);
        console.log("TOTAL",path,stop,cpu.getCycles()-start,diskReads-rd,diskWrites-wr);
        console.log(path,watch.count,'IRQ',irqCount-before,"during",watch.tick,watch.samples);
        assert.ok(screen().split('# applesoft '+path).at(-1).includes(expected));
        assert.ok(watch.count>0);
        if(graphics)assert.ok(watch.samples.some(([x,y])=>x===42&&y===99));
        if(stop)assert.equal(watch.count,stop);
        if(stop===270)assert.ok(watch.dispatched,"missing background dispatch");
        if(stop===1000&&process.env.MB_SLOT!=='0')assert.ok(watch.tick>0);
        globalThis.watch=null;
    };
    if(process.env.WIDTH){
        const long='1234567890123456789012345678901234567890ABCDEFGH';
        const session=async(commands,expected='')=>{
            globalThis.scripted=commands;
            await until('applesoft',expected);
            const reply=screen().split('# applesoft').at(-1);
            if(!expected)assert.equal(reply.trim(),'# _',reply);
            else assert.ok(reply.includes(expected));
            if(expected==='interrupted')assert.equal(globalThis.scripted,null);
            else assert.equal(globalThis.scripted.length,0);
            globalThis.scripted=null;
            assert.equal(col80,true);
            assert.equal(mmu.altzp,false);
            assert.equal(mmu.page2,false);
            assert.equal(bank,0);
            assert.equal(cpu.read(0x68fc),0);
            await until('cat /ram/test','ALIVE');
            assert.ok(screen().endsWith('ALIVE\n# _'));
        };
        await session([
            ['PR#3','EXIT TO SHELL',40],
            ['IN#3',null,80],
            ['PRINT "'+long+'"',null,80],
            ['10 INPUT A$','\n'+long,80],
            ['RUN\rHELLO80',null,80],
            ['PRINT "INPUT=";A$',null,80],
            ['CAT /pro','INPUT=HELLO80',80],
            ['PR#0','BAS HELLO',80],
            ['IN#0',null,40],['PRINT "FORTY"',null,40],
            ['PR#3','\nFORTY',40],['PR#0',null,80],['exit',null,40]
        ]);
        await session([['PR#3',null,40],['IN#3',null,80],['',null,80]],'interrupted');
        await session([['PR#2',null,40]],'restricted operation');
        await session([['IN#1',null,40]],'restricted operation');
        await until('sigwatch &','READY');
        globalThis.watch={count:0,stop:0,samples:[]};
        await session([
            ['10 PR#3:IN#3',null,40],
            ['20 PRINT "BEFORE-SWITCH"',null,40],
            ['30 FOR I=1 TO 300:NEXT I',null,40],
            ['40 PRINT "AFTER-SWITCH"',null,40],
            ['RUN',null,40],
            ['EXIT','BEFORE-SWITCH\nAFTER-SWITCH',80]
        ]);
        assert.ok(watch.dispatched);
        console.log('WIDTH PASS',nb,'dispatch confirmed');
        globalThis.watch=null;
        await until('kill -USR1 $!; wait','SIGUSR1 OK');
        return null;
    }
    if(process.env.FILES){
        globalThis.scripted=[
            ['10 PRINT 123'],['SAVE /pro/HELLO'],['SAVE /dos/HELLO','?SAVE ERROR'],
            ['RUN','?SAVE ERROR'],['CALL -936','123'],['PREFIX /pro'],['PREFIX'],['CAT','/pro'],
            ['LOAD HELLO','BAS HELLO'],['LIST'],['RUN','10  PRINT'],
            ['LOAD MISSING','\nOK'],['RUN','?FILE NOT FOUND'],
            ['PREFIX /dos','\nOK'],['CATALOG'],['RUN MULTI','BAS MULTI'],
            ['CALL -936','BOUNDARY'],['CALL -868'],['CALL -626'],
            ['CALL -198'],['CALL -1216'],['CALL -1223'],['CALL -936'],
            ['RUN /pro/HELLO'],['CALL 2048','\nOK']
        ];
        await until('applesoft','applesoft: restricted operation');
        assert.equal(globalThis.scripted.length,0);
        globalThis.scripted=null;
        await until('cat /ram/test','ALIVE');
        return null;
    }
    await run('/dos/HELLO','OK');
    if(!process.env.BENCH){
    await run('/pro/HELLO','OK');
    await run('/dos/MULTI','BOUNDARY');
    await run('/dos/VIDEO','',0,true);
    await run('/dos/BAD','restricted operation');
    await run('/dos/LOOP','interrupted',1000);
    await until('cat /ram/test','ALIVE');
    globalThis.waitInput=true;
    await run('/dos/INPUT','interrupted');
    globalThis.typeLine=true;
    await until('applesoft','\nDIRECT\n');
    await until('video','video: free');
    }
    await until('sigwatch &','READY');
    await run('/dos/LOOP','interrupted',270);
    await until('ps','sigwatch');
    assert.match(screen().split('# ps').at(-1),/ +(?:[2-9]|[1-9][0-9]+) +[0-9]+ +[0-9]+.*sigwatch/);
    await until('kill -USR1 $!; wait','SIGUSR1 OK');
    await until('cat /ram/test','ALIVE');
    console.log(screen());
    assert.deepEqual(original,disk);
    return null;
"""
s=s.replace("await until('','Cards: last scan');","await until('','Welcome to 2.65BSD');if(true){"+probe+"}")
if os.getenv('MYSTERY_TEST'):
    os.environ['YARD']=str(Path('rootfs/usr/local/applesoft/mystery/HGR/P3V0').resolve())
with tempfile.TemporaryDirectory() as work:
    root=Path(work)
    (root/'deps').symlink_to(Path(sys.argv[1]).resolve())
    (root/'test.po').write_bytes(v.data)
    (root/'boot.cjs').write_text(s)
    subprocess.run(['node','boot.cjs','--console'],cwd=root,check=True,
        env=dict(os.environ,TIMER='2',MB_SLOT=os.getenv('MB_SLOT','1'),BANKS=os.getenv('BANKS','1'),IMAGE=str(root/'test.po')))
    if os.getenv("SAVE_TEST") or os.getenv("DOS_TEST"):
        subprocess.run(["node","boot.cjs","--console"],cwd=root,check=True,
            env=dict(os.environ,TIMER="2",MB_SLOT="1",RELOAD="1",IMAGE=str(root/"next.po")))
