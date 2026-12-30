"""Install WIP6 on a private copy of the exact WIP5 hybrid disk."""
from pathlib import Path
import hashlib,sys,subprocess as sp
sys.path.insert(0,'tools')
from installbin import Volume
from aout import image
out=Path('v6/out')
out.mkdir(exist_ok=True)
disk=bytearray(Path('v5/V7-02739-WIP5.po').read_bytes())
assert hashlib.sha256(disk).hexdigest()=='cdef6e7d02967ff9c7358b8404656425dbf592f20a91807da63283761d544e77'
base=1026*512-4096
# End addresses are exclusive. ld65 rejects overflow in each window.
regions = {
    "AUX": (0x5461, 0x5492),
    "LARGE": (0x4b68, 0x4b77),
    "SLOT": (0x4f7d, 0x4faf),
    "DROP": (0x4281, 0x4284),
    "MAP": (0x3e92, 0x3ee0),
    "FAST": (0x54d1, 0x54f7),
    "READ": (0x421f, 0x4222),
    "STREAM": (0x550f, 0x5551),
    "PARENT": (0x452e, 0x4531),
    "FINISH": (0x43ff, 0x442e),
    "CACHE": (0x4273, 0x4276),
}
mem=[]
seg=[]
for name,(a,b) in regions.items():
    mem.append(f'M{name}:start=${a:x},size=${b-a:x},file="v6/out/{name}.bin";')
    seg.append(f'{name}:load=M{name},type=ro;')
(out/'v7.cfg').write_text('MEMORY {\n'+'\n'.join(mem)+'\n}\nSEGMENTS {\n'+'\n'.join(seg)+'\n}\n')
sp.run('ca65 -l v6/out/list v6/v7.s -o v6/out/v7.o'.split(),check=True)
sp.run('ld65 -C v6/out/v7.cfg v6/out/v7.o'.split(),check=True)
for name,(a,b) in regions.items():
    data=(out/(name+'.bin')).read_bytes()
    assert 0<len(data)<=b-a
    disk[base+a:base+b]=data.ljust(b-a,b'\xea')
vol=Volume(disk)
def install(cmd,src,limit,extra=''):
    # Mount and fsck parse their own argument line before splitting it.
    flags = ""
    if cmd == "fsck":
        flags = "-D RAW_ARGS -D CMD_fsck"
    elif cmd.endswith("mnt"):
        flags = "-D RAW_ARGS"
    args = (
        f"cl65 -t none --cpu 65c02 -Os -I x80 -I net3 -I kernel-src/native {flags} "
        f"-C v6/wide.cfg -m {out}/{cmd}.map -o {out}/{cmd} "
        f"x80/start.s {src} x80/lib.c {extra}"
    )
    sp.run(args.split(),check=True)
    end=next(int(r.split()[2],16) for r in (out/(cmd+'.map')).read_text().splitlines() if r.startswith('BSS '))
    print(cmd,hex(end),hex(limit))
    assert end<limit
    old=vol.entries(10).get(cmd)
    known=hashlib.sha256(vol.bytes(old)).hexdigest() if old else None
    vol.file(10,cmd,image((out/cmd).read_bytes(),4,entry=0x7000),0o101555,known)

def classic(name,source,options,parent):
    args=f'cl65 -t none --cpu 65c02 -Os -I x80 -I net3 -I kernel-src/native {options} -C x80/x.cfg -m {out}/{name}.map -o {out}/{name} x80/start.s {source} x80/lib.c'
    sp.run(args.split(),check=True)
    end=next(int(r.split()[2],16) for r in (out/(name+'.map')).read_text().splitlines() if r.startswith('BSS '))
    print(name,hex(end))
    assert end<(0xac00 if name=='pcopy' else 0xc000)
    inode=vol.entries(parent)[name]
    vol.file(parent,name,image((out/name).read_bytes(),68 if name=='ping' else 4),vol.word(vol.node(inode)),hashlib.sha256(vol.bytes(inode)).hexdigest())

install('fsck','v6/tools.c',0x9800)
install('dd','v6/dd.c',0xa000)
classic('pcopy','v6/tools.c','-D RAW_ARGS -D CMD_cp',vol.entries(2)['lib'])
ping=Path('v6/driver.c').read_text()
a=ping.index('int program(')
ping=ping[:a]+Path('v6/chain.inc').read_text()+ping[a:]
ping=ping.replace('puts80("cs0: use ifconfig, ping, udp or tcp");return 1;', 'return route(cmd,argc,argv);')
(out/'ping.c').write_text(ping)
classic('ping',out/'ping.c','v6/crystal.s',10)
if '--local' not in sys.argv:
    from clients import compile_clients
    compile_clients(install)
    import vfs
    vfs.build(vol,install)
path=Path('v6/V7-02739-WIP6.po')
path.write_bytes(disk)
sp.run(['python3','tools/fsck.py',path],check=True)
