import struct
from pathlib import Path

root = Path(__file__).parent
binaries = root / "bin"

def install(disk):
    dirs=disk.entries(2)
    for n in ('f77skip','f77lex','f77io','f77rel','f77cargs','f77type','f77index','f77complex','f77ctl','f77share','f77bound','f77decl','f77math','f77parse','f77sem','f77gen','f77static','f77ovld','f77'):
        data=(binaries/n).read_bytes()
        h=struct.unpack_from('<8H',data)
        assert h[0]==0o407 and h[7]==4,n
        disk.file(dirs['bin' if n=='f77' else 'lib'],n,data,0o101555)
    for n in ('f77super','f77boot','libF77.a','libI77.a'):
        disk.file(dirs['lib'],n,(binaries/n).read_bytes(),0o100644)
    for n in ('f77.mk','f77b.mk','f77o.mk','f77xf.mk','f77bf.mk','f77of.mk'):
        disk.file(dirs['lib'],n,(root/'runtime'/n).read_bytes(),0o100644)
    disk.file(dirs['lib'],'f77math.tbl',(root/'artifacts/f77math.tbl').read_bytes(),0o100644)
    disk.file(dirs['lib'],'f77.tbl',(root/'artifacts/f77.tbl').read_bytes(),0o100644)
