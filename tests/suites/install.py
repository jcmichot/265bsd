"""Install explicitly selected X80 passes on a copy, preserving file modes."""
import os
from pathlib import Path
import sys,hashlib,subprocess
from struct import pack
sys.path.insert(0,'tools')
from installbin import Volume
v=Volume(bytearray(Path(os.getenv('BASE_IMAGE','265bsd-02739.po')).read_bytes()))
names=sys.argv[1:] or [p.stem for p in Path('suites/work').glob('*.bin') if p.stem not in 'scanner'.split()]
for n in sorted(names):
 for folder in ('lib','bin'):
    parent=v.entries(2)[folder]
    ino=v.entries(parent).get(n)
    if not ino:continue
    old=v.bytes(ino)
    blob=Path('suites/work',n+'.bin').read_bytes()
    print(folder,n,len(old),len(blob))
    if n=='as':
        v.file(v.entries(2)['lib'],'as20',blob,0o101555)
        out=Path('suites/work/relay')
        subprocess.run(['cl65','-t','none','--cpu','65c02','-Os','-I','suites/work/x80','-C','x80/x.cfg','-o',out,'suites/work/x80/start.s','suites/relay.c'],check=True)
        data=out.read_bytes()
        blob=pack('<8H',0o407,len(data),0,0,0,0x8000,0,4)+data
    # cc and pcc are two names for the same inode on this private copy.
    if n=='pcc':
        assert v.entries(parent)['cc']==ino and v.word(v.node(ino)+2)==2
        v.put(v.node(ino)+2,1)
    v.file(parent,n,blob,v.word(v.node(ino)),hashlib.sha256(old).hexdigest())
    if n=='pcc':v.put(v.node(ino)+2,2)
    ov=Path('suites/work',n+'.ov')
    if ov.exists():v.file(parent,n+'.ov',ov.read_bytes(),0o100444)
    break
 else:raise ValueError(n)
Path(os.getenv('DEST_IMAGE','suites/mos.po')).write_bytes(v.data)
