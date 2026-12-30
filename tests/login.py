"""Drive the 65C02 console and check that input stays outside Readline."""
from pathlib import Path
import tempfile, sys, os, subprocess, hashlib
sys.path.insert(0,'tools')
from installbin import Volume
image=Volume(bytearray(Path(sys.argv[2]).read_bytes()))
ino=image.entries(11)['passwd']
old=image.bytes(ino).splitlines(keepends=True)[0]
# Put the target after a sector boundary and keep a trailing record.
before=b'other:*:42:20:Other:/home:/bin/sh\n'+b'# Unrelated entry\n'*30
after=b''.join(image.bytes(ino).splitlines(keepends=True)[1:])+b'locked:*:99:20:Test:/home:/bin/sh\n'
if os.getenv('COST'):
    rounds=int(os.environ['COST'])
    salt=old.split(b'$')[3]
    derived=hashlib.pbkdf2_hmac('sha256',b'root',salt,rounds)
    rec=b'root:$pbkdf2-sha256$%02d$%s$%s:0:0:Superuser:/root:/bin/sh\n'%(rounds,salt,derived.hex().encode())
    if rounds==int(old.split(b'$')[2]):
        assert rec==old
    else:
        image.file(11,'passwd',rec,0o100644,hashlib.sha256(image.bytes(ino)).hexdigest())
else:
    image.file(11,'passwd',before+old+after,0o100644,hashlib.sha256(image.bytes(ino)).hexdigest())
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
    if(process.env.COST){
        await prompt('root','Password:');
        await prompt('root','# _');
        assert.ok(screen().includes('Welcome to 2.65BSD'));
        console.log('BOOT PASS',process.env.COST);
        return;
    }
    await prompt('other','Password:');
    await prompt('root','login:');
    await prompt('root','Password:');
    await prompt('bad_secret','login:');
    assert.ok(screen().includes('Login incorrect') && !screen().includes('bad_secret'));
    await prompt('root','Password:');
    await prompt('root','# _');
    assert.ok(screen().includes('Welcome to 2.65BSD'));
    await until('uname -v','2.65BSD 0.27.39');
    await prompt('su other','Password:');
    await prompt('wrong','# _');
    await prompt('su','Password:');
    await prompt('bad_secret','# _');
    assert.ok(screen().includes('Login incorrect'));
    await prompt('su root','Password:');
    await prompt('root','# _');
    assert.ok(screen().includes('su: root'));
    await prompt('exit','# _');
    await prompt('passwd','Password:');
    await prompt('root','New password:');
    await prompt('first','Retype new password:');
    await prompt('second','# _');
    assert.ok(screen().includes('Passwords differ'));
    await prompt('passwd root','Password:');
    await prompt('root','New password:');
    await prompt('New-test9','Retype new password:');
    await prompt('New-test9','# _');
    console.log(screen());
    assert.ok(screen().includes('Password changed') && !screen().includes('New-test9'));
    await prompt('exit','login:');
    await prompt('root','Password:');
    await prompt('root','login:');
    await prompt('root','Password:');
    await prompt('New-test9','# _');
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

    if os.getenv('COST'): sys.exit(0)
    final=Volume((tmp/'post.po').read_bytes())
    db=final.bytes(final.entries(11)['passwd'])
    assert db.startswith(before) and db.endswith(after)
    assert 'ptmp' not in final.entries(11)
    entry=db[len(before):-len(after)]
    key=entry.split(b':')[1]
    _,algo,count,salt,digest=key.split(b'$')
    assert algo==b'pbkdf2-sha256' and salt not in old
    assert hashlib.pbkdf2_hmac('sha256',b'New-test9',salt,int(count)).hex().encode()==digest
    assert entry.split(b':')[2:]==old.split(b':')[2:]
    print('PASS independent PBKDF2, changed salt, unrelated rows preserved')
