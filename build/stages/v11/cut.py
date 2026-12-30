"""Freeze actual SmartPort sectors at four points of a sequential copy."""
import os,sys,subprocess,tempfile
from pathlib import Path
sys.path.append('tools')
from installbin import Volume
import fsck
image=bytearray(Path('v11/V7-02739-WIP11.po').read_bytes())
original=b''.join(bytes([i+1])*512 for i in range(40))
Volume(image).file(2,'sentinel',original,0o100644)
code=Path('tests/test-apple2js.cjs').read_text()
mark="    else await until('','Cards: last scan');"
assert mark in code
code=code.replace(mark,"""
    else {
        await until('','Welcome to 2.65BSD');
        let stage=0;
        const write=sp.writeBlock.bind(sp);
        sp.writeBlock=async(d,b,address)=>{
            const result=await write(d,b,address);
            if(d!==1||result)return result;
            const hi=address.hiByte(), lo=address.loByte();
            const which=address.readByte();
            if((stage===0 && b===1 && cpu.read(0x68b6)>0) ||
               (stage===1 && hi>=0xac && which===2 && address.inc(511).readByte()===2) ||
               (stage===2 && cpu.read(0x68b7) && hi>=0xac && which>12) ||
               (stage===3 && hi===0x69 && lo===0 && b>=1078 && !cpu.read(0x68b7))){
                const bytes=Buffer.from((await sp.getBinary(1)).data);
                fs.writeFileSync('cut'+stage+'.po',bytes);
                console.log('snapshot',stage++,b,hi);
            }
            return result;
        };
        await until('cp /sentinel /out','');
        assert.equal(stage,4);
        return null;
    }
""",1)
with tempfile.TemporaryDirectory() as t:
    wd=Path(t)
    (wd/'test.cjs').write_text(code)
    (wd/'test.po').write_bytes(image)
    (wd/'deps').symlink_to(Path(os.environ['DEPS']).resolve())
    env=dict(os.environ,BANKS=sys.argv[1],IMAGE='test.po',TIMER='0',MB_SLOT='0',INIT_TEST='1')
    subprocess.run(['node','test.cjs','--console'],cwd=wd,env=env,check=True)
    for i in range(4):
        before=wd/f'cut{i}.po'
        after=wd/f'fixed{i}.po'
        try:
            fsck.check(before)
        except ValueError as exc:
            assert 'blocs perdus' in str(exc),exc
        else:
            raise AssertionError("cut did not interrupt a reservation")
        fsck.check(before,after,reservations=True)
        fsck.check(after)
        disk=Volume(after.read_bytes())
        names=disk.entries(2)
        assert disk.bytes(names['sentinel'])==original
        data=disk.bytes(names['out'])
        assert original.startswith(data)
        print('PASS snapshot',i,'committed bytes',len(data))
    guest=Path('tests/test-apple2js.cjs').read_text().replace(mark,"""
    else {
        await until('','Welcome to 2.65BSD');
        await until('fsck -R','FSCK OK');
        await until('sync','');
        fs.writeFileSync('restored.po',Buffer.from((await sp.getBinary(1)).data));
        return null;
    }
""",1)
    (wd/'test.cjs').write_text(guest)
    for i in map(int,sys.argv[2:] or range(4)):
        env['IMAGE']=f'cut{i}.po'
        subprocess.run(['node','test.cjs','--console'],cwd=wd,env=env,check=True)
        fsck.check(wd/'restored.po')
        disk=Volume((wd/'restored.po').read_bytes())
        names=disk.entries(2)
        assert disk.bytes(names['sentinel'])==original
        assert original.startswith(disk.bytes(names['out']))
        print('PASS native',i)
