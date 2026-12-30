"""Install bounded kernel fragments on a private copy of WIP2."""
import hashlib,subprocess as sp,sys
from pathlib import Path
w=Path('v3')
raw=Path('netbase/WIP2.po').read_bytes()
assert hashlib.sha256(raw).hexdigest()=='f088756a22255d427a6668301142cb02db4cce22d79437c3cc91da9a6482b2bd'
disk=bytearray(raw)
base=1026*512-0x1000
regions=dict(DMA=(0x12ac,0x12ba),CHOOSE=(0x3eee,0x3f17),ALLOC=(0x45a9,0x45b7),
             COPY=(0x424d,0x42ae),LOOP=(0x437c,0x442e),INDIRECT=(0x45c1,0x45f8))
mem,seg=[],[]
for name,(a,b) in regions.items():
    mem.append(f'M{name}:start=${a:x},size=${b-a:x},file="v3/{name}.bin";')
    seg.append(f'{name}:load=M{name},type=ro;')
(w/'v7.cfg').write_text('MEMORY {\n'+'\n'.join(mem)+'\n}\nSEGMENTS {\n'+'\n'.join(seg)+'\n}\n')
sp.run('ca65 -l v3/list v3/v7.s -o v3/v7.o'.split(),check=True)
sp.run('ld65 -C v3/v7.cfg v3/v7.o'.split(),check=True)
for name,(a,b) in regions.items():
    data=(w/(name+'.bin')).read_bytes()
    assert 0<len(data)<=b-a
    disk[base+a:base+b]=data.ljust(b-a,b'\xea')
    print(name,len(data),b-a)
sys.path.insert(0,'tools')
from apps import install
install(disk)
path=w/'V7-02739-WIP3.po'
path.write_bytes(disk)
sp.run(['python3','tools/fsck.py',path],check=True)
