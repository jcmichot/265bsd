"""Install the X80 network checksum fix on the verified fsck image."""
from pathlib import Path
from hashlib import sha256
import sys, subprocess
sys.path.insert(0,'tools')
from installbin import Volume
from aout import image
v=Volume(bytearray(Path('check.po').read_bytes()))
assert sha256(v.data).hexdigest()=='f26d7297599d78f29ebb0797b127ff703aaceec520584ff65db659d0a1459fd9'
out=Path('lazy')
def run(cmd):
    subprocess.run(cmd.split(),check=True)
def read(p):
    return Path(p).read_text()
exec(read(out/'expand.py'))
(out/'bgcrc.c').write_text(read(out/'bgcrc.inc'))
run('cl65 -t none --cpu 65c02 -I x80 -I tmp5 -I net3 -I kernel-src/native -I kernel-src -I nfs3 -o lazy/bgcrc -Os -D BSD65_SOURCE_TREE -D LONG_ARGS -C x80/x20.cfg x80/start.s lazy/bgcrc.c lazy/extended.c')
exe=bytearray(image((out/'bgcrc').read_bytes(),4,entry=0x7000))
exe[19:22]=b'AV1'
i=v.entries(10)['cksum']
v.file(10,'cksum',bytes(exe),v.word(v.node(i)),sha256(v.bytes(i)).hexdigest())

# The first eleven blocks are outside the saved context extent.
lib=v.entries(2)['lib']
assert list(v.blocks(v.entries(lib)['.ctx0']))[0]==16931
run('cl65 -t none --cpu 65c02 -o lazy/bgline lazy/bgline.s')
data=(out/'bgline').read_bytes()
assert len(data)==50+82+512
for addr,count in [(0x8c91,50),(0x97e1,82)]:
    pos=65132*512+addr-0x8600
    v.data[pos:pos+count]=data[:count]
    data=data[count:]
v.data[16931*512:16932*512]=data
Path('bg.po').write_bytes(v.data)
