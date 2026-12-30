"""Boot real 65C02 code in a private Apple2js instance."""
from pathlib import Path
import tempfile,sys,os,subprocess
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'tools'))
src=Path('tests/test-apple2js.cjs').read_text()
mark="await until('','Cards: last scan');"
assert mark in src
probe=r"""
    await until('file /bin/bash-2.05b','MP1');
    await until('bash-2.05b -i','bash$ _');
    await until('echo TESX\x7fT','\nTEST\n');
    await until('echo BA\x14','\nAB\n');
    await until('echo test\x17NEW\x19','\nNEWtest\n');
    await until('echo A\x02Z\x1f','\nA\n');
    await until('\x10\x05B','\nAB\n');
    await until("echo word\x1bbOK-","\nOK-word\n");
    await until("echo FINDTHIS","\nFINDTHIS\n");
    await until("echo second","\nsecond\n");
    await until("\x12FIND\x05!","\nFINDTHIS!\n");
    await until('sleep 240 &','');
    await until('jobs -l','Running');
    await until('kill -STOP %1','');
    await until('jobs','Stopped');
    await until('bg %+','');
    await until("jobs -l","Running");
    if(!screen().split("bash$ jobs -l").at(-1).includes("Running"))throw Error(screen());
    await until('jobs -p','');
    await until('sleep 220 &','');
    await until('jobs','[2]+');
    await until('kill -STOP %-','');
    await until('jobs','[1]+  Stopped');
    if(!screen().split('bash$ jobs').at(-1).includes('[2]-  Running'))throw Error(screen());
    await until('kill -KILL %?leep','ambiguous job spec');
    await until('kill -KILL %2','');
    await until('kill -KILL %?leep','');
    await until('fg %1','no such job');
    await until('sleep 2 &','');
    await until('fg %1','bash$ _');
    await until('jobs','bash$ _');
    if(screen().split('bash$ jobs').at(-1).includes('Running'))throw Error(screen());
    await until('exit','# _');
    console.log('CONSOLE PASS',nb);return;

"""
with tempfile.TemporaryDirectory() as work:
    folder=Path(work)
    (folder/'deps').symlink_to(Path(sys.argv[1]).resolve())
    (folder/'boot.cjs').write_text(src.replace(mark,mark+probe))
    subprocess.run(['node','boot.cjs','--console'],cwd=folder,check=True,timeout=300,
        env=dict(os.environ,BANKS=sys.argv[2],TIMER='2',MB_SLOT='1',
                 IMAGE=str(Path('265bsd-02716.po').resolve()),INIT_TEST='1'))
