"""Measure the second interactive echo and identify its SmartPort reads."""
from pathlib import Path
import tempfile,sys,os,subprocess
src=Path('tests/test-apple2js.cjs').read_text()
src=src.replace("if(quick==='bench'){","if(true){",1)
src=src.replace("diskReads++;return read", """diskReads++;
        if(index>23&&index<=30) console.log('BLOCK',index,args[1]);
        return read""")
src=src.replace('let bank=0;', 'let bank=0,index=0,start=0,activeTest=false;')
src=src.replace('bankSwitches++;bank=v%nb;', 'if(bank!==v%nb)bankSwitches++;bank=v%nb;')
src=src.replace('keys.shift(); reads=0;', '''
    if(activeTest && keys.length){
        const now=cpu.getCycles();
        console.log('KEY',index++,keys[0],now-start,bankSwitches,diskReads);
        start=now; bankSwitches=0; diskReads=0;
        if(index===31)process.exit(0);
    }
    keys.shift(); reads=0;''')
mark="await until('','Cards: last scan');"
src=src.replace(mark,mark+r"""
    activeTest=true;
    keys.push(...Buffer.from('/bin/bash-2.05b -i\recho\recho\recho\rexit\r'));
    await until('', 'exit');
    throw Error('Second echo not reached');
""")
with tempfile.TemporaryDirectory() as work:
    folder=Path(work)
    (folder/'deps').symlink_to(Path(sys.argv[1]).resolve())
    (folder/'boot.cjs').write_text(src)
    subprocess.run(['node','boot.cjs','--console'],cwd=folder,check=True,
        env=dict(os.environ,BANKS='64',TIMER='2',MB_SLOT='1',
                 IMAGE=str(Path(sys.argv[2]).resolve()),INIT_TEST='1'))
