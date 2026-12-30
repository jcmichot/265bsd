"""Tester les changements d'identité sur le seul enfant de la sonde."""
from pathlib import Path
import subprocess,sys,os
sys.path.insert(0,'../tools')
from installbin import Volume
from aout import image
variant=sys.argv[1]
disk=Volume(bytearray(Path('../265bsd-02734.po' if variant=='cc' else 'out/bsd65.po').read_bytes()))
probe=bytearray()
def expect(n):
    # CMP immédiat, BEQ saute le BRK exit d'échec.
    probe.extend([0xc9,n,0xf0,2,0,1])
def call(op,arg,expected):
    for i in (0,1):
        probe.extend([0xa9,(arg>>(8*i))&255,0x8d,4+i,0x9f])
    probe.extend([0,op])
    expect(expected)
def get(op,value):
    call(op,0,value&255)
    for addr,n in [(4,value>>8),(128,value&255),(129,value>>8)]:
        probe.extend([0xad,addr,0x9f])
        expect(n)
get(24,0)
get(47,0)
call(46,0x8000,255)
call(23,0xffff,255)
call(46,513,0)
get(47,513)
call(23,258,0)
get(24,258)
call(23,0,255)
call(46,0,255)
get(24,258)
get(47,513)
# L'enfant a désormais UID 258 et GID 513. Contrôler le chemin non root.
for path,mode,expected in [('/pub4',0o100644,3),('/priv4',0o100600,255)]:
    disk.file(2,path[1:],b'controle',mode)
    for i,c in enumerate(path.encode()+b'\0'):
        probe.extend([0xa9,c,0x8d,16+i,0x9f])
    call(5,0,expected)
    if expected==3:call(6,3,0)
for ch in b'IDPASS\n':
    probe.extend([0xa9,ch,0x20,0,3])
probe.extend([0,1])
disk.file(2,'idcheck',image(bytes(probe),0),0o100555)
name='w/check'+variant
Path(name+'.po').write_bytes(disk.data)
src=Path('../tests/test-apple2js.cjs').read_text()
mark="await until('','Cards: last scan');"
Path(name+'.cjs').write_text(src.replace(mark,mark+"""
    await until('run idcheck','IDPASS');
    return null;
""",1))
subprocess.run(['node',name+'.cjs','--console'],check=True,env=dict(os.environ,BANKS='1',TIMER='2',MB_SLOT='1',INIT_TEST='1',IMAGE=name+'.po'))
