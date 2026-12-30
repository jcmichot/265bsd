"""Install the cc65 X80 client and manual in the fresh hybrid image."""
from pathlib import Path
from struct import pack
import sys
sys.path.insert(0,'../../tools')
from installbin import Volume
image=Path('../../rebuilt.po')
v=Volume(bytearray(image.read_bytes()))
raw=Path('raw').read_bytes()
binary=pack('<8H',0o407,len(raw),0,0,0,0x7000,0,4)+raw
assert 'rsync' not in v.entries(10)
v.file(10,'rsync',binary,0o101555)
parent=2
for name in ['usr','man','man1']:
    parent=v.entries(parent)[name]
v.file(parent,'rsync.1',Path('../rsync.1').read_bytes(),0o100444)
assert v.bytes(v.entries(10)['rsync'])==binary
image.write_bytes(v.data)
