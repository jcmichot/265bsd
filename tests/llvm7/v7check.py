"""Tester les limites de longueur V7 et le nom réservé sur un disque jetable."""
from pathlib import Path
import sys,os,subprocess
sys.path.insert(0,'../tools')
from installbin import Volume
from aout import image
disk=Volume(bytearray(Path('out/bsd65.po').read_bytes()))
code=bytearray()
def store(i,value):
    code.extend([0xa9,value,0x8d,i,0x9f])
def test(n,arg,result):
    store(4,arg)
    code.extend([0,n,0xc9,result,0xf0,2,0,1])
def path(name):
    for i,c in enumerate(name.encode()+b'\0'):store(16+i,c)
for name in ['/tmp/z','/tmp/abcdefghijklmn','/tmp/net','/net3']:
    path(name)
    test(5,2,3)
    test(6,3,0)
    test(5,0,3)
    test(6,3,0)
    test(62,0,0)
    test(5,0,255)
path('/net')
test(5,2,255)
for c in b'V7PASS\n':code.extend([0xa9,c,0x20,0,3])
code.extend([0,1])
disk.file(2,'v7check',image(bytes(code),0),0o100555)
Path('w/v7check.po').write_bytes(disk.data)
src=Path('../tests/test-apple2js.cjs').read_text()
mark="await until('','Cards: last scan');"
assert mark in src
Path('w/v7check.cjs').write_text(src.replace(mark,mark+"""
    await until('run v7check','V7PASS');
    return null;
""",1))
for banks in ['1','31']:
    subprocess.run(['node','w/v7check.cjs','--console'],check=True,env=dict(os.environ,BANKS=banks,TIMER='2',MB_SLOT='1',INIT_TEST='1',IMAGE='w/v7check.po'))
