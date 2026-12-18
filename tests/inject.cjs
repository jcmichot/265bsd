    // Le premier bloc provient du contrôleur simulé. Le 65C02 appelle
    // ensuite le script de production, exécuté dans un processus Lua.
    const child=require('child_process').spawn('texlua',['tests/adapter.lua'],{stdio:['pipe','pipe','inherit']});
    const send=child.stdin._handle, receive=child.stdout._handle;
    send.setBlocking(true);receive.setBlocking(true);
    let interruptHD=false;
    function transfer(){
        const request=Buffer.alloc(522), response=Buffer.alloc(513);
        for(let i=0;i<6;i++)request[i]=main.read(0,0x42+i);
        for(let i=0;i<4;i++)request[6+i]=main.read(8,0xa0+i);
        // Deliver Ctrl-C only after hd has advanced to block 2.
        if(interruptHD && request[1]===0xf0 && request[0]===1 &&
           request.readUInt16LE(4)===2 && ++interruptHD===2){
            keys.push(3);
            interruptHD=false;
        }
        const ptr=request.readUInt16LE(2);
        if((request[0]===4||request[0]===5)){request.writeUInt16LE(0x2f0,2);request.writeUInt32LE(Math.floor(cpu.getCycles()/1023)+Number(process.env.JUMP_MS||0)>>>0,10);}
        if(request[0]===2)for(let i=0;i<512;i++)request[10+i]=main.read((ptr+i)>>8,(ptr+i)&255);
        assert.equal(fs.writeSync(send.fd,request),522);
        let done=0;
        while(done<513){
            const n=fs.readSync(receive.fd,response,done,513-done);
            if(!n)throw Error('Lua stopped');
            done+=n;
        }
        main.write(2,254,response[0]);
        if(request[0]===6){main.write(2,252,response[21]);main.write(2,253,response[22]);}
        if(request[0]===6)for(let i=0;i<20;i++)main.write(2,0xb2+i,response[i+1]);
        if((request[0]===4||request[0]===5))for(let i=0;i<(request[0]===5?5:4);i++)main.write(2,240+i,response[1+i]);
        if(request[0]===1)for(let i=0;i<512;i++)main.write((ptr+i)>>8,(ptr+i)&255,response[i+1]);
    }
    const originalWrite=main.write.bind(main);
    main.write=(p,o,v)=>{
        if(p===2&&o===255&&v===182&&main.read(8,160)===66)transfer();
        originalWrite(p,o,v);
    };
