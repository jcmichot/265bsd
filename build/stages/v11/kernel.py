"""Patch only the fixed 0.27.39 WIP8 ABI. All limits are exclusive."""
from pathlib import Path
import subprocess as sp
out=Path('v11/out')
def patch(disk):
    base=1026*512-4096
    areas=dict(AUX=(0x51e7,0x5227),CREDIT=(0x564b,0x5695),
               LIMIT=(0x68b8,0x68c0),COUNT=(0x3edc,0x3ee0),EXTRA=(0x554b,0x5551))
    assert disk[base+0x68b2]==0x60 and disk[base+0x3edc:base+0x3ee0]==bytes([234])*4
    mem,seg=[],[]
    for key,(a,b) in areas.items():
        mem.append(f'M{key}: start=${a:x},size={b-a},file="{out}/{key}";')
        seg.append(f'{key}: load=M{key},type=ro;')
    cfg=out/'patch.cfg'
    cfg.write_text('MEMORY {\n'+'\n'.join(mem)+'\n}\nSEGMENTS {\n'+'\n'.join(seg)+'\n}')
    sp.run(['cl65','-t','none','-C',cfg,'-o',out/'unused','v11/fast.s'],check=True)
    for key,(a,b) in areas.items():
        data=(out/key).read_bytes()
        assert 0<len(data)<=b-a
        disk[base+a:base+a+len(data)]=data
    offset=disk.index(b'CS8900A SLOT ')+0x5b3
    assert disk[offset:offset+3]==bytes.fromhex('a00420')
    sp.run(['cl65','-t','none','-o',out/'probe','v11/probe.s'],check=True)
    data=(out/'probe').read_bytes()
    assert len(data)<=0xff
    disk[offset:offset+len(data)]=data
