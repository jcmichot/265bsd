"""Contrôle du retour des trois appels rapides avec les IRQ du banc."""
from pathlib import Path
import subprocess,sys,os
sys.path.insert(0,'../tools')
from installbin import Volume
from aout import image
subprocess.run(['cl65','-t','none','-C','app.cfg','-o','w/stress','w/stress.s'],check=True)
disk=Volume(bytearray(Path('out/bsd65.po').read_bytes()))
disk.file(2,'stress',image(Path('w/stress').read_bytes(),0),0o100555)
Path('w/stress.po').write_bytes(disk.data)
src=Path('../tests/test-apple2js.cjs').read_text()
mark="await until('','Cards: last scan');"
assert mark in src
Path('w/stress.cjs').write_text(src.replace(mark,mark+"""
    const before=irqCount;
    await until('run stress','FASTPASS');
    console.log(nb,'IRQ delta',irqCount-before);
    return null;
""",1))
for banks in ['1','31']:
    subprocess.run(['node','w/stress.cjs','--console'],check=True,env=dict(os.environ,BANKS=banks,TIMER='2',MB_SLOT='1',INIT_TEST='1',IMAGE='w/stress.po'))
