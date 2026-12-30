"""Verify 16-bit identities, group access and nested su in both shells."""
from pathlib import Path
import tempfile, sys, os, subprocess, hashlib
sys.path.insert(0,'tools')
from installbin import Volume
image=Volume(bytearray(Path(sys.argv[2]).read_bytes()))
ino=image.entries(11)['passwd']
# Verify both bytes of the ID fields using a disposable third account.
db=image.bytes(ino)
name=b'visitor'
salt=b'0123456789abcdef0123456789abcdef'
digest=hashlib.pbkdf2_hmac('sha256',b'test-key',salt,8).hex().encode()
entry=name+b':$pbkdf2-sha256$08$'+salt+b'$'+digest+b':513:301:Visitor:/home:/bin/sh\n'
image.file(11,'passwd',db+entry,0o100644,hashlib.sha256(db).hexdigest())
group=image.bytes(image.entries(11)['group'])
image.file(11,'group',group+b'project:*:777:demo,visitor\n',0o100644,hashlib.sha256(group).hexdigest())
# Both files belong to root. Only one grants access to group 777.
for filename,mode in [('shared',0o100640),('private',0o100600)]:
    image.file(14,filename,b'ACCESS-OK\n' if filename=='shared' else b'PRIVATE-DATA\n',mode)
    image.put(image.node(image.entries(14)[filename])+6,777)
source=Path('tests/test-apple2js.cjs').read_text()
mark="    if(quick==='readonly'||quick==='discard'||process.env.PHASOR_MODE)await until"
probe=r"""
    async function prompt(input,expected) {
        reads=0;
        if(input!==null) keys.push(...Buffer.from(input+'\r'));
        const start=cpu.getCycles();
        for(let i=0;i<80000;i++){
            for(let j=0;j<2000;j++){
                if([0xc000+256*drive,0x801,0x1000].includes(cpu.getPC())) active=true;
                step();
            }
            if(reads>3 && !keys.length && screen().endsWith(expected)){
                console.log(expected,cpu.getCycles()-start);
                return;
            }
            if(i===5000)console.log(screen());
            await tick();
        }
        throw Error('timeout '+expected+'\n'+screen());
    }
    await prompt(null,'login:');
    await prompt('visitor','Password:');
    await prompt('test-key','$ _');
    const check = async (command,expected,ps='$ _')=>{
        await prompt(command,ps);
        console.log(screen().split('\n').slice(-4).join('\n'));
        if(!screen().split('\n').slice(-4).includes(expected))throw Error(screen());
    };
    async function permissions(ps) {
        await check('cat /home/shared','ACCESS-OK',ps);
        await prompt('cat /home/private',ps);
        assert.ok(!screen().split('cat /home/private').pop().includes('PRIVATE-DATA'));
    }
    const ids='echo $USER $UID $EUID $GID $EGID $GROUPS';
    const guest='visitor 513 513 301 301 301 777';
    const root='root 0 0 0 0 0';
    await check(ids,guest);
    await permissions('$ _');
    await check('echo $LOGNAME $HOME','visitor /home');
    await prompt('su root','Password:');
    await prompt('root','# _');
    await check(ids,root,'# _');
    await prompt('exit','$ _');
    await check(ids,guest);
    await check("bash -c '"+ids+"'",guest);
    const bp='bash$ _';
    await prompt('bash',bp);
    await check('echo $BASH_VERSION','1.14.7-bsd65',bp);
    await check(ids,guest,bp);
    await permissions(bp);
    await prompt('su root','Password:');
    await prompt('root',bp);
    await check(ids,root,bp);
    await check('cat /home/private','PRIVATE-DATA',bp);
    await prompt('exit',bp);
    await check(ids,guest,bp);
    await permissions(bp);
    await prompt('exit','$ _');
    await check(ids,guest);
    console.log('SHELL ID PASS');
    return;
"""
assert mark in source
with tempfile.TemporaryDirectory() as work:
    tmp=Path(work)
    (tmp/'deps').symlink_to(Path(sys.argv[1]).resolve())
    (tmp/'input.po').write_bytes(image.data)
    (tmp/'boot.cjs').write_text(source.replace(mark,probe+mark))
    subprocess.run(['node','boot.cjs','--console'],cwd=tmp,check=True,
        env=dict(os.environ,BANKS=sys.argv[3],TIMER='0',MB_SLOT='0',INIT_TEST='1',IMAGE=str(tmp/'input.po'),NO_AUTOLOGIN='1'))

