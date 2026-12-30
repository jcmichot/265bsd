"""Drive the 65C02 console and check that input stays outside Readline."""
from pathlib import Path
import tempfile, sys, os, subprocess, hashlib
sys.path.insert(0,'tools')
from installbin import Volume
image=Volume(bytearray(Path(sys.argv[2]).read_bytes()))
ino=image.entries(11)['passwd']
old=image.bytes(ino).splitlines(keepends=True)[0]
# Root-owned fixtures with and without group write.
home=image.entries(14)['demo']
for name,mode in [('extra',0o100660),('team',0o100660),('private',0o100600)]:
    image.file(home,name,b'LOCK',mode)
    image.put(image.node(image.entries(home)[name])+6,100 if name=='extra' else 20)
from aout import image as executable
with tempfile.TemporaryDirectory() as build:
    binary=Path(build)/'uidtest'
    source_file=binary.with_suffix('.s')
    source_file.write_bytes(Path('tests/uid-fork.s').read_bytes())
    subprocess.run(['cl65','-t','none','-C','kernel-src/app.cfg','-o',str(binary),str(source_file)],check=True)
    image.file(10,'uidtest',executable(binary.read_bytes(),0),0o100555)
    image.file(10,'noexec',executable(binary.read_bytes().replace(b'CHILD-OK',b'BAD-EXEC'),0),0o100744)
    source_file.write_bytes(Path('tests/uid2.s').read_bytes())
    subprocess.run(['cl65','-t','none','-C','kernel-src/app.cfg','-o',str(binary),str(source_file)],check=True)
    image.file(10,'credtest',executable(binary.read_bytes(),0),0o106555)
    image.put(image.node(image.entries(10)['credtest'])+6,33)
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
    await prompt('demo','Password:');
    await prompt('demo','$ _');
    await prompt('echo $USER $HOME','$ _');
    console.log(screen());
    assert.ok(screen().includes('demo /home/demo'));
    await prompt('id','$ _');
    console.log(screen());
    assert.ok(screen().includes('uid=100 gid=20'));
    assert.ok(screen().includes('user=demo +100'));
    await prompt('echo EXTRA >/home/demo/extra','$ _');
    await prompt('run /bin/credtest','$ _');
    console.log(screen());
    assert.ok(screen().includes('CREDS-OK'));
    await prompt('run /bin/uidtest','$ _');
    console.log(screen());
    assert.ok(screen().includes('CHILD-OK'));
    await prompt('run /bin/noexec','$ _');
    assert.ok(!screen().includes('BAD-EXEC'));
    await prompt('cat /home/demo/private','$ _');
    assert.ok(!screen().includes('LOCK'));
    await prompt('cat /home/demo/team','$ _');
    assert.ok(screen().includes('LOCK'));
    await prompt('echo OK >/home/demo/test','$ _');
    await prompt('chmod 600 /home/demo/test','$ _');
    await prompt('chown 0 /home/demo/test','$ _');
    await prompt('chmod 666 /etc/group','$ _');
    await prompt('echo NO >/etc/forbid','$ _');
    await prompt('echo NO >/root/forbid','$ _');
    await prompt('echo NO >/etc/group','$ _');
    await prompt('echo YES >/home/demo/team','$ _');
    await prompt('echo NO >/home/demo/private','$ _');
    await prompt('passwd root','$ _');
    assert.ok(screen().includes('permission denied'));
    await prompt('passwd','Password:');
    await prompt('demo','New password:');
    await prompt('Demo-New','Retype new password:');
    await prompt('Demo-New','$ _');
    console.log(screen());
    assert.ok(screen().includes('Password changed'));
    await prompt('echo NO >/etc/group','$ _');
    await prompt('su root','Password:');
    await prompt('wrong','$ _');
    await prompt('su root','Password:');
    await prompt('root','# _');
    await prompt('echo ADMIN >/root/proof','# _');
    await prompt('chown 123 /root/proof','# _');
    await prompt('chgrp 99 /root/proof','# _');
    await prompt('exit','$ _');
    await prompt('echo NO >/root/proof','$ _');
    console.log(screen());
    await prompt('exit','login:');
    await prompt('root','Password:');
    await prompt('root','# _');
    await prompt('su demo','Password:');
    await prompt('Demo-New','$ _');
    await prompt('exit','# _');
    await until('fsck','FSCK OK');
    fs.writeFileSync('post.po', Buffer.from((await sp.getBinary(1)).data));
    console.log('LOGIN PASS');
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

    final=Volume((tmp/'post.po').read_bytes())
    assert final.bytes(ino).splitlines(keepends=True)[0]==old
    files=final.entries(home)
    assert final.bytes(files['extra']).strip()==b'EXTRA'
    node=final.node(files['test'])
    assert final.word(node)&0o777==0o600
    assert (final.word(node+4),final.word(node+6))==(100,20)
    assert final.bytes(files['test']).strip()==b'OK'
    assert final.bytes(files['team']).strip()==b'YES'
    assert final.bytes(files['private'])==b'LOCK'
    assert final.bytes(final.entries(11)['group'])==image.bytes(image.entries(11)['group'])
    assert 'forbid' not in final.entries(11)
    root=final.entries(final.entries(2)['root'])
    proof=final.node(root['proof'])
    assert (final.word(proof+4),final.word(proof+6))==(123,99)
    assert 'forbid' not in root and final.bytes(root['proof']).strip()==b'ADMIN'
    print('PASS owner, group, other, su and logout')
