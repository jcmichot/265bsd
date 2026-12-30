"""Install WIP8 on a private copy of the exact WIP7 hybrid disk."""
from pathlib import Path
import hashlib,sys,subprocess as sp
sys.path.insert(0,'tools')
from installbin import Volume
from aout import image
out=Path('v8/out')
out.mkdir(exist_ok=True)
disk=bytearray(Path('v7/V7-02739-WIP7.po').read_bytes())
assert hashlib.sha256(disk).hexdigest()=='d48beed158a56ce46cebd610410aa299d988c3d2b33748939ff48b026d66ed96'
vol=Volume(disk)
def install(cmd,src,limit,extra=''):
    args = (
        f"cl65 -t none --cpu 65c02 -Os -I x80 -I net3 -I kernel-src/native "
        f"-C v8/wide.cfg -m {out}/{cmd}.map -o {out}/{cmd} "
        f"x80/start.s {src} x80/lib.c {extra}"
    )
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
install('csdiag','v8/driver.c',0xa800,'v8/crystal.s')
sp.run('cl65 -t none --cpu 65c02 -Os -I x80 -I kernel-src/native -C x80/x.cfg -o v8/out/router x80/start.s v8/router.c x80/lib.c'.split(),check=True)
ino=vol.entries(10)['ping']
vol.file(10,'ping',image((out/'router').read_bytes(),68),vol.word(vol.node(ino)),hashlib.sha256(vol.bytes(ino)).hexdigest())

path=Path('v8/V7-02739-WIP8.po')
path.write_bytes(disk)
sp.run(['python3','tools/fsck.py',path],check=True)
