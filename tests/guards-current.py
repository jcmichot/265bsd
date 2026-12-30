"""Run native heap guard checks against the distributed disk."""
from pathlib import Path
import os
import subprocess
import sys
import tempfile
sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
from installbin import Volume

with tempfile.TemporaryDirectory() as work:
    root = Path(work)
    (root/'deps').symlink_to(Path(sys.argv[1]).resolve())
    v = Volume(bytearray(Path('265bsd-02716.po').read_bytes()))
    v.file(2,'guards.c',Path('tests/memory-current/guards.c').read_bytes(),0o100644)
    (root/'test.po').write_bytes(v.data)
    script = Path('tests/test-apple2js.cjs').read_text()
    marker = "await until('','Cards: last scan');"
    assert marker in script
    probe = r"""
    if(nb===64){
        await until('cc -o guards guards.c','OBJECT BYTES');
        fs.writeFileSync('ready.po',Buffer.from((await sp.getBinary(1)).data));
    }
    const cases=[
        ['o','heap overflow',134], ['u','heap underflow',134],
        ['d','double free',134], ['i','invalid free',134],
        ['r','invalid realloc',134], ['m','heap metadata corrupt',134],
        ['e','heap overflow',134], ['l','memory leak, 2 blocks, 52 bytes',0],
        ['s','stack overflow',139], ['a','guards passed',0]
    ];
    const records=[];
    for(const [mode,kind,status] of cases){
        const cmd='guards '+mode;
        globalThis.breakStack=mode==='s';
        globalThis.pendingKind=mode==='a'?null:kind;
        globalThis.firstWrite=null;
        await until(cmd,'');
        const reply=screen().split('# '+cmd+'\n').at(-1).split('\n# _')[0];
        assert.ok(!reply.includes('UNEXPECTED SURVIVAL'),reply);
        assert.ok(reply.includes(kind),reply);
        assert.ok(!breakStack);
        const line=reply.replace('clean exit\n','').replaceAll('\n','').trim();
        if(mode!=='a'){
            assert.ok(firstWrite,'journal write not observed');
            assert.ok(firstWrite.includes(line),firstWrite);
            assert.ok(/pid [0-9]+ \(guards\)/.test(line),line);
            if(status)assert.ok(line.endsWith('signal '+(status-128)),line);
            records.push(line);
        }
        globalThis.pendingKind=null;
        await until('echo $?','');
        const result=screen().split('# echo $?\n').at(-1).split('\n')[0];
        assert.equal(result,String(status),screen());
        console.log('console before disk:',line,'status',result);
        if(mode==='a')continue;
        await until('tail /var/log/messages','');
        const log=screen().split('# tail /var/log/messages\n').at(-1).replaceAll('\n','');
        assert.ok(log.includes(line),log);
        if(status)assert.ok(log.endsWith('exit status '+status+'# _'),log);
        await until('ps -m','STACK-PEAK');
        assert.ok(!screen().split('# ps -m').at(-1).includes('guards'));
    }
    fs.writeFileSync('events.txt',records.join('\n'));
    fs.writeFileSync('journal.po',Buffer.from((await sp.getBinary(1)).data));
    await until('sysctl vm.stack','vm.stack.faults: 1');
    await until('sysctl vm.heap','vm.heap.liveexit: 1');
    await until('sysctl kern.textcheck','kern.textcheck: 0');
    await until('keep=retained','');
    await until('produce | consume','STREAM OK');
    await until('echo $keep','retained');
    assert.equal(screen().split('# echo $keep').at(-1).trim().split('\n')[0],'retained');
    await until('sleep 240 &','');
    await until('ps -m','STACK-PEAK');
    console.log(screen().split('# ps -m').at(-1));
    assert.ok(screen().split('# ps -m').at(-1).includes('sleep'));
    await until('killall sleep','');
    await until('start sigwatch','READY');
    await until('killall -USR1 sigwatch','SIGUSR1 OK');
    await until('fsck','FSCK OK');
    return null;
"""
    script=script.replace('                step();',"""
                // Capture the screen at the first V7 write while the
                // fault is latched. The diagnostic may span sectors.
                if(globalThis.pendingKind && !globalThis.firstWrite &&
                   pc===0x880 && cpu.read(0xe0f3) && cpu.read(0x42)===2 &&
                   cpu.read(0x46)+256*cpu.read(0x47)<65090)
                    globalThis.firstWrite=screen();
                if(globalThis.breakStack && pc===0x820){
                    // The user stack has just been saved by suspend.
                    cpu.write(0x9e00,0);
                    globalThis.breakStack=false;
                }
                step();""",1)
    (root/'boot.cjs').write_text(script.replace(marker,marker+probe))
    for banks, image in [('64','test.po'),('1','ready.po')]:
        env = dict(os.environ, BANKS=banks, MB_SLOT='1', TIMER='2',
                   INIT_TEST='1', IMAGE=str(root/image))
        subprocess.run(['node','boot.cjs','--console'],cwd=root,env=env,check=True,timeout=240)
        # Read the V7 file from the saved disk, independently of the cache.
        disk=Volume((root/'journal.po').read_bytes())
        ino=2
        for name in ('var','log','messages'):
            ino=disk.entries(ino)[name]
        events=(root/'events.txt').read_text().splitlines()
        lines=disk.bytes(ino).decode('ascii').splitlines()
        assert len(events)==9
        for event in events:
            assert lines.count(event)==1,(event,lines)
        print('PASS persisted V7 records',len(events))
        print('PASS',banks,'aux banks',flush=True)
