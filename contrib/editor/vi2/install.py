"""Integrate the X80 editors in the freshly built hybrid image."""
from pathlib import Path
from hashlib import sha256
import sys
sys.path.insert(0,'../tools')
from installbin import Volume
BASE='a4a45a2a5032451f36af040cfde3ce79ca2d1fbac483715147e55ce2e06c3480'

def verify(disk):
    lib=disk.entries(disk.entries(2)['lib'])
    for name in ('viblock','viex','vire'):
        assert disk.bytes(lib[name])==Path(name).read_bytes()
    entries=disk.entries(disk.entries(2)['bin'])
    ino=entries['ue']
    assert entries['ee']==ino and disk.word(disk.node(ino)+2)==2
    assert sha256(disk.bytes(ino)).hexdigest()=='3cb96395ac85081cd80c3bd9cc73e7690a91b29f0ee66a9755536d48daf679ef'
    assert disk.bytes(entries['nano'])==Path('../nano/nano').read_bytes()
    assert sha256(disk.bytes(entries['nano'])).hexdigest()=='299535a3fc6a26e85a5ac7504462c0218cc0ab831e00b44b8d8cdf93e39f421c'
    assert disk.bytes(entries['vi'])==Path('vi').read_bytes()
    assert sha256(disk.bytes(entries['vi0'])).hexdigest()==BASE

def image(path):
    base=Path(path).read_bytes()
    disk=Volume(bytearray(base))
    parent=disk.entries(2)['bin']
    disk.file(parent,'ue',Path('../ue3/ue').read_bytes(),0o101555)
    ino=disk.entries(parent)['ue']
    disk.add(parent,'ee',ino)
    links=disk.node(ino)+2
    disk.put(links,disk.word(links)+1)
    disk.file(parent,'nano',Path('../nano/nano').read_bytes(),0o101555)
    disk.file(parent,'vi0',disk.bytes(disk.entries(parent)['vi']),0o101555)
    disk.file(parent,'vi',Path('vi').read_bytes(),0o101555,known=BASE)
    for name in ('viblock','viex','vire'):
        disk.file(disk.entries(2)['lib'],name,Path(name).read_bytes(),0o100555)
    docs=2
    for part in ('usr','local','265BSD'):
        docs=disk.entries(docs)[part]
    disk.file(docs,'EDITOR.TXT',Path('../docs/ascii/EDITOR.TXT').read_bytes(),0o100644)
    verify(disk)
    return disk

if __name__=='__main__':
    data=image(sys.argv[1]).data
    Path(sys.argv[2]).write_bytes(data)
