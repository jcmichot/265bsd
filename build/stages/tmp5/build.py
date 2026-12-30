"""Install WIP5 onto the exact WIP4 image. The original disk is read-only."""
from pathlib import Path
import hashlib,sys,subprocess
sys.path.insert(0,'tools')
from installbin import Volume
from aout import image
out=Path('tmp5')
d=bytearray(Path('TMPFS-WIP4-02740.po').read_bytes())
assert hashlib.sha256(d).hexdigest()=='1c85eaa3f1d9b9070049c6a782930f6edfa5f210e4ce5e8e7e3dd65f9b314bf3'
v=Volume(d)
def array(name,data):
    return 'static u8 '+name+'[]={'+','.join(str(i) for i in data)+'};\n'
def assemble(name):
    subprocess.run(['cl65','-t','none','-o',out/name,out/(name+'.s')],check=True)
    return (out/name).read_bytes()
gate=assemble('gate')
module=assemble('fast')
assert len(gate)==95 and len(module)==4096
code=array('driver',gate)+array('fast',module)
# Entry addresses are specific to the WIP4 kernel.
for name,addr,before,after in [
    ("borrow",0x3467,"20253c","20ad63"),
    ("selectVolume",0x34dd,"20253c","20ad63"),
    ('hook',0x47eb,'ad83080d3966','ad39664c0010'),
    ('verify',0x12cd,'208523b280d068','2087080900d068'),
    ('advance',0x437c,'ad46660d4766','209763eaeaea')]:
    start=1026*512+addr-4096
    assert d[start:start+len(bytes.fromhex(before))]==bytes.fromhex(before)
    code+=array(name,bytes.fromhex(after))
(out/'driver.h').write_text(code)
for name,source in [('tmpboot','tmpboot'),('mount','tools')]:
    opts=['-D','CMD_mount','-D','RAW_ARGS'] if name=='mount' else []
    subprocess.run(['cl65','-t','none','--cpu','65c02','-Os','-D','BSD65_SOURCE_TREE',*opts,
                    '-I','tmp5','-I','x80','-C','x80/x.cfg','-m',out/(name+'.map'),
                    '-o',out/name,'x80/start.s',out/(source+'.c'),'x80/lib.c'],check=True)
    end=next(int(r.split()[2],16) for r in (out/(name+'.map')).read_text().splitlines() if r.startswith('BSS '))
    print(name,hex(end))
    assert end<0xb600
    i=v.entries(10)[name]
    v.file(10,name,image((out/name).read_bytes(),4),v.word(v.node(i)),hashlib.sha256(v.bytes(i)).hexdigest())
Path('TMPFS-WIP5-02740.po').write_bytes(d)
