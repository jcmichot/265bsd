"""Rebuild both experimental images from the unmodified hybrid disk."""
from pathlib import Path
from hashlib import sha256
import subprocess as sp
import sys
sys.path[:0]=['tools','nfs3']
from installbin import binaries,Volume

work=Path('netbase')
out=work/'out'
out.mkdir(exist_ok=True)
original=Path(sys.argv[1]).read_bytes()
assert sha256(original).hexdigest()=='4ace16f16ce8ab0513f9472c48370d38a64245ee79f07cb937c28c109beaabce'

def assemble(src,start,size):
    obj=out/'driver.o'
    raw=out/'driver.bin'
    sp.run(['ca65',src,'-o',obj],check=True)
    sp.run(['ld65','-t','none','--start-addr',hex(start),obj,'-o',raw],check=True)
    data=raw.read_bytes()
    assert len(data)<=size,(start,len(data))
    return data

# Reuse the page loop from NFS with the frozen resident cc65 ABI.
src=Path('nfs3/burst.s').read_text()
src=src.replace('.import popax, _counters, _dataread, _setlow, _sethigh',"""
popax=$5abb
_counters=$eff7
_dataread=$58b9
_setlow=$58b5
_sethigh=$58ab""").replace('.importzp ptr1','ptr1=$88')
(out/'burst.s').write_text(src)
burst=assemble(out/'burst.s',0x8520,224)
word=assemble(work/'word.s',0xa8b6,54)

def put(raw,addr,data):
    pos=16+addr-0x8000
    assert pos+len(data)<=len(raw)
    raw[pos:pos+len(data)]=data

def write_image(stage,programs):
    # Preserve all V7 block numbers, mode bits, timestamps and free lists.
    disk=bytearray(original)
    vol=Volume(disk)
    for name,data in programs.items():
        ino=vol.entries(10)[name]
        assert (len(data)+511)//512==(vol.size(ino)+511)//512
        vol.put(vol.node(ino)+10,len(data))
        for index,block in enumerate(vol.blocks(ino)):
            piece=data[index*512:(index+1)*512]
            disk[block*512:block*512+len(piece)]=piece
        assert vol.bytes(ino)==data
    path=work/f'WIP{stage}.po'
    path.write_bytes(disk)
    sp.run(['python3','tools/fsck.py',path],check=True)

programs={n:bytearray(d) for n,d in binaries(original) if n in ('ftp','wget','smb','nfs')}
for name,data in programs.items():
    if name in ('ftp','wget'):
        put(data,0x8520,burst)
    put(data,0xa8b6,word)
write_image(1,programs)

from clients import rebuild
rebuild(programs)
from remote import rebuild_remote
rebuild_remote(programs,original,word)
from crystal import make_ping
programs["ping"]=make_ping(dict(binaries(original))["ping"])
write_image(2,programs)
