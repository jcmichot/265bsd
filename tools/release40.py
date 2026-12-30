"""Promote the exact hybrid WIP12, preserving inode numbers and extents."""
from pathlib import Path
from hashlib import sha256
from installbin import Volume
import sys

raw=bytearray(Path('v12/V7-02739-WIP12.po').read_bytes())
assert sha256(raw).hexdigest()=='d6b2d8fc05550a16f55b5d276c0c61217cd9c15694f86e66aee94f6968c86d42'
disk=Volume(raw)
seen=set()
def update(ino,path):
    if ino in seen:
        return
    seen.add(ino)
    kind=disk.word(disk.node(ino)) & 0xf000
    if kind==0x4000:
        for name,child in disk.entries(ino).items():
            if name not in ('.','..'):
                update(child,path+'/'+name)
        return
    if kind!=0x8000:
        return
    before=bytes(disk.bytes(ino))
    if path.startswith('/usr/local/265BSD/') and path.endswith('.TXT'):
        after=(Path('tests/release40/ascii')/Path(path).name).read_bytes()
    elif path=='/unix' or path.startswith(('/bin/','/usr/man/')):
        after=before.replace(b'0.27.39',b'0.27.40')
    else:
        return
    if after==before:
        return
    blocks=list(disk.blocks(ino))
    assert (len(after)+511)//512==len(blocks),path
    for i,block in enumerate(blocks):
        part=after[i*512:i*512+512]
        raw[block*512:block*512+len(part)]=part
    disk.put(disk.node(ino)+8,len(after)>>16)
    disk.put(disk.node(ino)+10,len(after)&65535)
    assert disk.bytes(ino)==after
update(2,'')
assert b'2.65BSD 0.27.40 APPLE2E' in raw[1026*512:1075*512]
assert len(raw)==65535*512
Path(sys.argv[1]).write_bytes(raw)
