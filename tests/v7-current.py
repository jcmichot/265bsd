"""Run process utilities, both shells and the V7 library on a private disk."""
from pathlib import Path
import tempfile,subprocess,sys,os
sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
from installbin import Volume
src=Path('tests/test-apple2js.cjs').read_text()
mark="await until('','Cards: last scan');"
assert mark in src
probe=r"""
    let failures=0;
    async function run(cmd,needle){
        await until(cmd,'');
        const result=screen().split(cmd+'\n').at(-1).split('\n').slice(0,-1).join('\n');
        console.log(cmd,'=>',result);
        if(needle && !result.includes(needle)){ failures++; console.log('FAIL',cmd,needle); }
        return result;
    }
    async function checkListings(){
        const original=await run('/bin/ls /etc','motd');
        assert.equal(await run('ls /etc','motd'),original);
        assert.equal(await run('l /etc','root'),await run('/bin/ls -la /etc','root'));
        assert.equal(await run('lf /usr','bin/'),await run('/bin/ls -FCa /usr','bin/'));
    }
    if(process.env.LIBTEST){
        await run('cc -o check check.c','');
        await run('check','v7 syscalls OK');
        await run('echo $?','0');
    }else{
        await checkListings();
        await run('bash','');
        await run('alias',"l='ls -la'");
        await checkListings();
        await run('unalias l','');
        await run('ls /etc','motd');
        await run('exit','');
        await run('cal 9 1752','September 1752');
        await run('factor 84','2 2 3 7');
        await run('primes 10 20','11\n13\n17\n19');
        await run('tty','/dev/console');
        await run('tsort graph','red');
        await run('uniq -c dup','2 apple');
        await run('checkeq bad','Unfinished EQ');
        await run('join -a one two','a foo red\na foo blue\na bar red\na bar blue\nb two\nc three');
        await run('grep -n pear aa','3:pear');
        await run('comm -12 aa bb','pear');
        await run('cmp -l aa bb','1 141 142');
        await run('fgrep -in APP aa','1:apple');
        await run('look -f PE aa','pear');
        await run('cat aa | random 1','apple');
        await run('split -2 aa part','');
        await run('echo $?','0');
        await run('cat partaa','apple');
        await run('cat partab','pear');
        await run('tail +2 aa','orange\npear');
        await run('tail -1 aa','pear');
        await run('head -n 2 aa','apple\norange');
        await run('yes ok | head','ok\nok');
    }
    await until('fsck','FSCK OK');
    if(failures) throw Error('V7 regression');
    return null;
"""
with tempfile.TemporaryDirectory() as work:
    folder=Path(work)
    (folder/'deps').symlink_to(Path(sys.argv[1]).resolve())
    v=Volume(bytearray(Path('265bsd-02739.po').read_bytes()))
    for name,data in [('one',b'a foo\na bar\nb two\n'),('two',b'a red\na blue\nc three\n'),('graph',b'red blue\nblue pink\n'),('bad',b'.EQ\n'),('dup',b'apple\napple\npear\n'),('aa',b'apple\norange\npear\n'),('bb',b'blue\npear\n'),('check.c',Path('tests/v7lib.c').read_bytes())]:
        v.file(2,name,data,0o100644)
    (folder/'test.po').write_bytes(v.data)
    (folder/'boot.cjs').write_text(src.replace(mark,mark+probe))
    subprocess.run(['node','boot.cjs','--console'],cwd=folder,check=True,timeout=240,
        env=dict(os.environ,BANKS=sys.argv[2],TIMER='2',MB_SLOT='1',IMAGE=str(folder/'test.po'),INIT_TEST='1'))
