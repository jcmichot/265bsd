"""Usage from project root: python3 tests/v7cache/bench.py deps disk.po base.lbl."""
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
    # Compare identical parent permissions and entries on private copies.
    if os.getenv("MATCH_UID"):
        if "demo" not in volume.entries(14):
            volume.directory(14,"demo")
        volume.put(volume.node(14),0o40777)
    if os.getenv('SPLIT') in ('2','3'):
        # Leave exactly 16 fully occupied sectors above the next free inode.
        # Link all 128 empty files into a separate directory for fsck.
        busy=volume.directory(14,'busy')
        for ino in range(8192,8064,-1):
            node=volume.node(ino)
            assert volume.word(node)==0
            volume.data[node:node+64]=bytes(64)
            volume.put(node,0o100644)
            volume.put(node+2,1)
            volume.put(934,volume.word(934)-1)
            volume.add(busy,'file'+str(ino),ino)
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
    let inodeCalls=0,blockCalls=0,slotCalls=0;
    const timings=[], frames=[];
    // Match the caller's return address and stack depth. Tail calls can
    // complete several nested measurements at the same instruction.
    function sample(command){
        const pc=cpu.getPC(),now=cpu.getCycles();
        while(frames.length && frames.at(-1).ret===pc){
            let frame=frames.pop();
            if(cpu.getState().sp===frame.sp)
                timings.push([command,frame.name,now-frame.start,cpu.getState().a+(frame.name==="create"?256*cpu.getState().x:0),inodeCalls-frame.i,blockCalls-frame.b,slotCalls-frame.s,sectorLog.slice(frame.sectorLog)]);
        }
        let name=labels[pc];
        if(!name)return;
        if(name==='inodeAddress'){inodeCalls++;return;}
        if(name==='readblk'){blockCalls++;return;}
        if(name==='v7Slot'){slotCalls++;return;}
        if(!['create','linkfile','unlinkfile'].includes(name))return;
        if(pc>=0xa000 && pc<0xc000 && !command.startsWith('run '))return;
        const s=cpu.getState().sp;
        const byte=i=>cpu.read(256+((s+i)&255));
        const ret=(1+byte(1)+256*byte(2))&65535;
        frames.push({i:inodeCalls,b:blockCalls,s:slotCalls,sectorLog:sectorLog.length,name,ret,sp:(s+2)&255,start:now});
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
    const separate=['1','2','3'].includes(process.env.SPLIT);
    await prompt(separate?'cd /home':'cd /tmp',ps);
    if(!separate)await prompt('mkdir sub',ps);
    if(process.env.SPLIT==='3'){
        // Keep earlier files live. Check every allocated number, including
        // the change of sector at the ninth allocation.
        for(let i=0;i<12;i++){
            await prompt('echo data >seq'+i,ps,true);
            assert.equal(timings.at(-1)[3],8064-i);
        }
        await prompt('rm seq3',ps);
        await prompt('rm seq8',ps);
        await prompt('echo high >high',ps,true);
        await prompt('echo low >low',ps,true);
        assert.equal(timings[12][3],8061);
        assert.equal(timings[13][3],8056);
        fs.writeFileSync('post.po', Buffer.from((await sp.getBinary(1)).data));
        fs.writeFileSync('samples',JSON.stringify(timings));return;
    }
    for(let i=0;i<3;i++){
        for(const cmd of ['echo test >sub/f','ln sub/f sub/g','rm sub/g','rm sub/f']){
            await prompt(separate?cmd.replaceAll('sub/',''):cmd,ps,true);
        }
    }
    assert.equal(timings.length,12);
    if(process.env.SPLIT==='2')
        assert.ok(timings.filter(row=>row[1]==='create').every(row=>row[3]===8064));
    assert.ok(timings.every(row=>row[3]!==0));
    // Repeat outside the timings and validate the on-disk links before cleanup.
    await prompt('echo durable >probe',ps);
    await prompt('ln probe probe2',ps);
    fs.writeFileSync('links.po', Buffer.from((await sp.getBinary(1)).data));
    await prompt('rm probe',ps);
    await prompt('cat probe2',ps);
    assert.ok(screen().split('cat probe2').pop().includes('durable'));
    await prompt('rm probe2',ps);
    fs.writeFileSync('post.po', Buffer.from((await sp.getBinary(1)).data));
    fs.writeFileSync('samples',JSON.stringify(timings));return;
"""
    (tmp/'boot.cjs').write_text(src.replace(marker,probe+marker))
    subprocess.run(['node','boot.cjs','--console'],cwd=tmp,check=True,stdout=sys.stderr,
        env=dict(os.environ,BANKS='1',TIMER='0',MB_SLOT='0',INIT_TEST='1',IMAGE=str(tmp/'input.po'),
                 NO_AUTOLOGIN='1',ACCOUNT=account,LABELS=json.dumps(symbols)))
    if os.getenv('SPLIT')=='3':
        v=Volume((tmp/'post.po').read_bytes())
        entries=v.entries(14)
        assert entries['high']==8061 and entries['low']==8056
        for i in range(12):
            if i not in (3,8):
                assert entries['seq'+str(i)]==8064-i
    else:
        v=Volume((tmp/'links.po').read_bytes())
        folder=v.entries(2)['home' if os.getenv('SPLIT') in ('1','2') else 'tmp']
        entries=v.entries(folder)
        assert entries['probe']==entries['probe2']
        assert v.word(v.node(entries['probe'])+2)==2
        v=Volume((tmp/'post.po').read_bytes())
        assert not {'probe','probe2'}.intersection(v.entries(folder))
        assert not {'f','g'}.intersection(v.entries(folder if os.getenv('SPLIT') in ('1','2') else v.entries(folder)['sub']))
    subprocess.run(['python3','tools/fsck.py',str(tmp/'post.po')],check=True,stdout=sys.stderr)
    print((tmp/'samples').read_text())
