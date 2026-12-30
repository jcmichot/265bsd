"""Install WIP7 on a private copy of the exact WIP6 hybrid disk."""
from pathlib import Path
import hashlib,sys,subprocess as sp
sys.path.insert(0,'tools')
from installbin import Volume
from aout import image
out=Path('v7/out')
out.mkdir(exist_ok=True)
disk=bytearray(Path('v6/V7-02739-WIP6.po').read_bytes())
assert hashlib.sha256(disk).hexdigest()=='d163c009aa56bc41c6a345ad8c5c236607df57112611e2a660715f21ad690822'
base=1026*512-4096
# End addresses are exclusive. ld65 rejects overflow in each window.
regions = {
    "EXTRA": (0x554b,0x5551),
    "DIRECT": (0x4286,0x42ae),
    "CALL": (0x45ee,0x45f1),
    "CREDIT": (0x564b,0x5695),
}
mem=[]
seg=[]
for name,(a,b) in regions.items():
    mem.append(f'M{name}:start=${a:x},size=${b-a:x},file="v7/out/{name}.bin";')
    seg.append(f'{name}:load=M{name},type=ro;')
(out/'v7.cfg').write_text('MEMORY {\n'+'\n'.join(mem)+'\n}\nSEGMENTS {\n'+'\n'.join(seg)+'\n}\n')
sp.run('ca65 -l v7/out/list v7/fast.s -o v7/out/v7.o'.split(),check=True)
sp.run('ld65 -C v7/out/v7.cfg v7/out/v7.o'.split(),check=True)
for name,(a,b) in regions.items():
    data=(out/(name+'.bin')).read_bytes()
    assert 0<len(data)<=b-a
    disk[base+a:base+b]=data.ljust(b-a,b'\xea')
vol=Volume(disk)
def install(cmd,src,limit,extra=''):
    args = (
        f"cl65 -t none --cpu 65c02 -Os -I x80 -I net3 -I kernel-src/native "
        f"-C v7/wide.cfg -m {out}/{cmd}.map -o {out}/{cmd} "
        f"x80/start.s {src} x80/lib.c {extra}"
    )
    sp.run(args.split(),check=True)
    end=next(int(r.split()[2],16) for r in (out/(cmd+'.map')).read_text().splitlines() if r.startswith('BSS '))
    print(cmd,hex(end),hex(limit))
    assert end<limit
    old=vol.entries(10).get(cmd)
    known=hashlib.sha256(vol.bytes(old)).hexdigest() if old else None
    vol.file(10,cmd,image((out/cmd).read_bytes(),4,entry=0x7000),0o101555,known)

# Keep V6's VFS readers. Only standalone clients use larger payloads.
from clients import compile_clients
compile_clients(install)

# W5100 SMB2 GET: assemble replies through the existing exact-read
# loop. Keep the 2 KiB hardware ring and first recv unchanged.
# The path argument is consumed by CREATE before reading the file.
# 0xafac + 4 + 80 + 3584 = 0xbe00, leaving the stack untouched.
ino=vol.entries(10)['smb']
raw=vol.bytes(ino)
code=bytearray(raw)
for pc,opcode in ((0x8f35,0xe9),(0x8f41,0xa2),(0x878b,0xe9)):
    offset=16+pc-0x8000
    assert code[offset:offset+2]==bytes([opcode,8])
    code[offset+1]=14
for i,b in enumerate(vol.blocks(ino)):
    data=code[i*512:(i+1)*512]
    disk[b*512:b*512+len(data)]=data
assert vol.bytes(ino)==code
path=Path('v7/V7-02739-WIP7.po')
path.write_bytes(disk)
sp.run(['python3','tools/fsck.py',path],check=True)
