"""Install bounded kernel fragments on a private copy of WIP3."""
import hashlib,subprocess as sp,sys
from pathlib import Path
w=Path('v4')
(w/"out").mkdir(exist_ok=True)
raw=Path('v3/V7-02739-WIP3.po').read_bytes()
assert hashlib.sha256(raw).hexdigest()=='bee1812d0a83de42c100969781dbe031a575d094c9ffc48609626a2b795666c3'
disk=bytearray(raw)
base=1026*512-0x1000
regions=dict(TAIL=(0x424d,0x42ae),LINK=(0x45ee,0x45f1),HOOK=(0x45a3,0x45a6),VERIFY=(0x562c,0x5695),LOOP=(0x437c,0x442e))
mem,seg=[],[]
for name,(a,b) in regions.items():
    mem.append(f'M{name}:start=${a:x},size=${b-a:x},file="v4/{name}.bin";')
    seg.append(f'{name}:load=M{name},type=ro;')
(w/'v7.cfg').write_text('MEMORY {\n'+'\n'.join(mem)+'\n}\nSEGMENTS {\n'+'\n'.join(seg)+'\n}\n')
sp.run('ca65 -l v4/list v4/v7.s -o v4/v7.o'.split(),check=True)
sp.run('ld65 -C v4/v7.cfg v4/v7.o'.split(),check=True)
for name,(a,b) in regions.items():
    data=(w/(name+'.bin')).read_bytes()
    assert 0<len(data)<=b-a,(name,len(data),b-a)
    disk[base+a:base+b]=data.ljust(b-a,b'\xea')
    print(name,len(data),b-a)
# X80-20 changes DMA from $7600 to $6c00. Both the entry and the
# reverse table must follow the two new absolute operands. Pad with
# zero XOR deltas so the subsequent RTC and floppy entries don't move.
old = bytes.fromhex("3d561a45561a4e561a56561a68561a")
new = bytes.fromhex("3d561a44561a") + bytes.fromhex("445600")*3
assert disk.count(old)==2
assert disk[base+0x563b:base+0x563e]==bytes.fromhex("590076")
assert disk[base+0x5642:base+0x5645]==bytes.fromhex("590077")
disk = disk.replace(old,new)
sys.path.insert(0,'tools')
if '--kernel' not in sys.argv:
    from clients import install
    install(disk)
path=w/'V7-02739-WIP4.po'
path.write_bytes(disk)
sp.run(['python3','tools/fsck.py',path],check=True)
