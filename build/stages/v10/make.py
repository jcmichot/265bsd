"""Install WIP10 on a private copy of the exact WIP9 hybrid disk."""
from pathlib import Path
import hashlib,sys,subprocess as sp
sys.path.insert(0,'tools')
from installbin import Volume
from aout import image
out=Path('v10/out')
out.mkdir(exist_ok=True)
disk=bytearray(Path('v9/V7-02739-WIP9.po').read_bytes())
assert hashlib.sha256(disk).hexdigest()=='2271debd8442164efac2ed7a870960fa71f3d8ce4cf981f27fcd0b009246451b'
vol=Volume(disk)
def install(cmd,src,limit,extra=''):
    args = (
        f"cl65 -t none --cpu 65c02 -Os -I x80 -I net3 -I kernel-src/native "
        f"-C v10/wide.cfg -m {out}/{cmd}.map -o {out}/{cmd} "
        f"x80/start.s {src} x80/lib.c {extra}"
    )
    if cmd.endswith('mnt'): args=args.replace('cl65 ', 'cl65 -D RAW_ARGS ')
    sp.run(args.split(),check=True)
    end=next(int(r.split()[2],16) for r in (out/(cmd+'.map')).read_text().splitlines() if r.startswith('BSS '))
    print(cmd,hex(end),hex(limit))
    assert end<limit
    old=vol.entries(10).get(cmd)
    known=hashlib.sha256(vol.bytes(old)).hexdigest() if old else None
    vol.file(10,cmd,image((out/cmd).read_bytes(),4,entry=0x7000),0o101555,known)

from clients import compile_clients
compile_clients(install)
# Keep each original allocation when replacing fixed-size overlays.
def replace(parent,name,data):
    ino=vol.entries(parent)[name]
    assert len(data)==vol.size(ino)
    for i,b in enumerate(vol.blocks(ino)):
        part=data[512*i:512*i+512]
        disk[b*512:b*512+len(part)]=part
    assert vol.bytes(ino)==data

from readers import build
build(vol,replace)
def classic(name,source,options,parent):
    args=f'cl65 -t none --cpu 65c02 -Os -I x80 -I net3 -I kernel-src/native {options} -C x80/x.cfg -m {out}/{name}.map -o {out}/{name} x80/start.s {source} x80/lib.c'
    sp.run(args.split(),check=True)
    end=next(int(r.split()[2],16) for r in (out/(name+'.map')).read_text().splitlines() if r.startswith('BSS '))
    print(name,hex(end))
    assert end<(0xac00 if name=='pcopy' else 0xc000)
    inode=vol.entries(parent)[name]
    vol.file(parent,name,image((out/name).read_bytes(),68 if name=='ping' else 4),vol.word(vol.node(inode)),hashlib.sha256(vol.bytes(inode)).hexdigest())

classic('pcopy','v10/tools.c v10/bank.s','-D RAW_ARGS -D CMD_cp',vol.entries(2)['lib'])
path=Path('v10/V7-02739-WIP10.po')
path.write_bytes(disk)
sp.run(['python3','tools/fsck.py',path],check=True)
