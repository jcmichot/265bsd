"""Usage from project root: python3 tests/v7cache/names.py deps disk.po base.lbl."""
import sys,json,os,tempfile,subprocess
from pathlib import Path
deps,disk,label_file=sys.argv[1:]
account=os.getenv('BENCH_USER','root')
symbols={int(a,16):n[2:] for _,a,n in (l.split() for l in Path(label_file).read_text().splitlines())}
with tempfile.TemporaryDirectory() as work:
    tmp=Path(work)
    (tmp/'deps').symlink_to(Path(deps).resolve())
    sys.path.insert(0,'tools')
    from installbin import Volume
    volume=Volume(bytearray(Path(disk).read_bytes()))
    # Resolve find through the unique V7 vtable of this exact image.
    import struct
    rev={v:k for k,v in symbols.items()}
    kernel=volume.data[1026*512:1070*512]
    key=struct.pack('<HH',rev['create'],rev['unlinkfile'])
    assert kernel.count(key)==1
    symbols[struct.unpack_from('<H',kernel,kernel.index(key)-2)[0]]='lookup'
    guest=Path(__file__).with_name('names.bin').read_bytes()
    header=struct.pack("<8H",0o407,len(guest),0,0,0,0x8000,0,0)
    volume.file(2,"nprobe",header+guest,0o100555)
    (tmp/'input.po').write_bytes(volume.data)
    del volume
    src=Path('tests/test-apple2js.cjs').read_text()
    marker="    if(quick==='readonly'||quick==='discard'||process.env.PHASOR_MODE)await until"
    assert marker in src
    probe=r"""
    const labels=JSON.parse(process.env.LABELS), user=process.env.ACCOUNT;
    const sectorLog=[];let pendingIO=false;
    for (const op of ['readBlock','writeBlock']){
        const original=sp[op].bind(sp);
        sp[op]=(...args)=>{pendingIO=true;sectorLog.push([op[0],args[1]]);return original(...args);};
    }
    const timings=[],frames=[];
    const lookup=Number(Object.keys(labels).find(k=>labels[k]==='lookup'));
    let call=null,inner=null;
    function sample(){
        const pc=cpu.getPC();
        if(!call && pc>=0x8000 && pc<0x8050 && cpu.read(pc)===0 &&
           [5,91].includes(cpu.read(pc+1))){
            call={op:cpu.read(pc+1),ret:pc+2,start:cpu.getCycles(),lookups:[]};
        }
        if(!call)return;
        if(pc===lookup){
            const s=cpu.getState().sp,byte=i=>cpu.read(256+((s+i)&255));
            inner={start:cpu.getCycles(),ret:1+byte(1)+256*byte(2)};
        }
        if(inner && pc===inner.ret){
            assert.equal(cpu.getState().a+256*cpu.getState().x,4);
            call.lookups.push(cpu.getCycles()-inner.start);
            inner=null;
        }
        if(pc===call.ret){
            call.cycles=cpu.getCycles()-call.start;
            timings.push(call);call=null;
        }
    }
    async function prompt(command,end,profile=false){
        reads=0;frames.length=0;
        if(command!==null)keys.push(...Buffer.from(command+'\r'));
        for(let i=0;i<80000;i++){
            for(let j=0;j<1000;j++){
                if(!active&&[0xc000+256*drive,0x801,0x1000].includes(cpu.getPC()))active=true;
                if(profile)sample(command);
                step();
                if(pendingIO){pendingIO=false;await tick();}
            }
            if(reads>3&&!keys.length&&screen().endsWith(end)){
                if(profile)console.error(JSON.stringify(timings.at(-1)),screen().split('\n').slice(-3).join(' '));
                return;
            }
            if(i%6000===5999) console.error(cpu.getPC(),timings.length,JSON.stringify(timings.slice(-3)));
            if(i%20===0)await tick();
        }
        throw Error(screen());
    }
    const ps=user==='root'?'# _':'$ _';
    await prompt(null,'login:');await prompt(user,'Password:');await prompt(user,ps);
    await prompt('run nprobe',ps,true);
    console.error(JSON.stringify(timings));
    assert.equal(timings.length,16);
    timings.forEach((v,i)=>{
        assert.equal(v.op,i%2?91:5);
        assert.equal(v.lookups.length,i%2?1:(process.env.SINGLE_OPEN?1:2));
    });
    fs.writeFileSync('samples',JSON.stringify(timings));return;
"""
    (tmp/'boot.cjs').write_text(src.replace(marker,probe+marker))
    subprocess.run(['node','boot.cjs','--console'],cwd=tmp,check=True,stdout=sys.stderr,
        env=dict(os.environ,BANKS='1',TIMER='0',MB_SLOT='0',INIT_TEST='1',IMAGE=str(tmp/'input.po'),
                 NO_AUTOLOGIN='1',ACCOUNT=account,LABELS=json.dumps(symbols)))
    print((tmp/'samples').read_text())
