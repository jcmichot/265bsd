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
    if(process.env.NATIVE){
        await run('cc -o check check.c','');
        await run('export CHECK=before','');
        await run('check','process suite OK');
        await run('echo $?','0');
    }else{
        for(let shell of ['sh','bash-1.14.7']){
            if(shell!='sh')await run('/bin/'+shell,'');
            await run('env','HOSTNAME=265bsd.domain.tld');
            await run('env -i ONE=1 TWO=2','ONE=1\nTWO=2');
            await run('printenv USER','root');
            await run('printenv PATH','/bin:/usr/bin:/usr/local/bin');
            await run('export PHRASE="two words"','');
            await run('printenv PHRASE','two words');
            await run('unset PHRASE','');
            await run('PRIVATE=abc','');
            assert.equal(await run('printenv PRIVATE',''),'');
            await run('export PRIVATE','');
            await run('printenv PRIVATE','abc');
            await run('env -i PRIVATE=def printenv PRIVATE','def');
            await run('PRIVATE=ghi printenv PRIVATE','ghi');
            await run('printenv PRIVATE','abc');
            await run('export LONG=abcdefghijklmnopqrstuvwxyz0123456789abcdefghijk','');
            await run('printenv LONG','abcdefghijklmnopqrstuvwxyz0123456789abcdefghijk');
            await run('unset LONG PRIVATE','');
            await run('env | grep TERM','TERM=apple80');
        }
        await run('exit','');
        await run('produce | consume','STREAM OK');
        await run("consume < data","STREAM OK");
        await run('mkfifo /tmp/myfifo','');
        await run('ls -l /tmp/myfifo','prw');
        await until('clear','');
        await run('consume < /tmp/myfifo &','');
        await until('produce > /tmp/myfifo','');
        await until('wait','STREAM OK');
        await run('jobs','No scheduled tasks');
    }
    await until('fsck','FSCK OK');
    if(failures) throw Error('V7 regression');
    return null;
"""
with tempfile.TemporaryDirectory() as work:
    folder=Path(work)
    (folder/'deps').symlink_to(Path(sys.argv[1]).resolve())
    v=Volume(bytearray(Path('265bsd-02716.po').read_bytes()))
    v.file(2,'check.c',Path('tests/process-current.c').read_bytes(),0o100644)
    v.file(2,'data',bytes(range(128))*16,0o100644)
    (folder/'test.po').write_bytes(v.data)
    (folder/'boot.cjs').write_text(src.replace(mark,mark+probe))
    subprocess.run(['node','boot.cjs','--console'],cwd=folder,check=True,timeout=240,
        env=dict(os.environ,BANKS=sys.argv[2],TIMER='2',MB_SLOT='1',IMAGE=str(folder/'test.po'),INIT_TEST='1'))
