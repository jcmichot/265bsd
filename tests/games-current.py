"""Run installed games and both shell search paths on an Apple2js disk copy."""
from pathlib import Path
import tempfile,subprocess,sys,os
sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
from installbin import Volume
src=Path('tests/test-apple2js.cjs').read_text()
mark="await until('','Cards: last scan');"
assert mark in src
probe=r"""
    const path='/bin:/usr/bin:/usr/local/bin';
    async function run(cmd,needle){
        console.log('RUN',JSON.stringify(cmd));
        await until(cmd,needle);
        console.log(screen().split('\n').slice(-5).join('\n'));
    }
    await run('echo $PATH',path);
    await run('hello','HELLO FROM DISK');
    await run('produce | consume','STREAM OK');
    await run('fortune saying','GAMES OK');
    await run('fortu\tsaying','GAMES OK');
    await run('PATH=/bin:/usr/bin','');
    await run('fortune saying || echo MISSING','MISSING');
    await run('PATH='+path,'');
    await run('fortune saying','GAMES OK');
    await run('bash','bash$');
    await run('echo $PATH',path);
    await run('fortune saying','GAMES OK');
    await run('exit','# _');
    await run('/usr/local/bin/fortune saying','GAMES OK');
    await run('arithmetic + 1\rq','Rights 0');
    await run('hangman words\ra\rb\rc\rd\re\rf\rg\r\x04','you win');
    await run('quiz state capital\r:q','Right 0');
    await run('lantern\re\rq','Light 27');
    await run('fish\rn\r2\r\x04','your hand');
    await run('backgammon\rn\rb\ry\r\r\x04','white rolls');
    await run('chess\re2e4\rq','Black:');
    await run('exit','');
    await run('echo $PATH',path);
    await run('fortune saying','GAMES OK');
    await run('fsck','FSCK OK');
    return null;
"""
with tempfile.TemporaryDirectory() as work:
    folder=Path(work)
    (folder/'deps').symlink_to(Path(sys.argv[1]).resolve())
    v=Volume(bytearray(Path('265bsd-02716.po').read_bytes()))
    v.file(2,'saying',b'GAMES OK\n',0o100644)
    v.file(2,'words',b'abcdefg\n',0o100644)
    (folder/'test.po').write_bytes(v.data)
    (folder/'boot.cjs').write_text(src.replace(mark,mark+probe))
    subprocess.run(['node','boot.cjs','--console'],cwd=folder,check=True,timeout=240,
        env=dict(os.environ,BANKS=sys.argv[2],TIMER='2',MB_SLOT='1',
                 IMAGE=str(folder/'test.po'),INIT_TEST='1'))
