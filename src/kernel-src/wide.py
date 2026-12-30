"""Generate reversible X80-20 runtime fixups from a second ld65 layout."""
from pathlib import Path
import subprocess
import os
import struct
out=Path('out')
alt=out/'wide'
alt.mkdir(exist_ok=True)
layout=Path('bsd.cfg').read_text().replace('file="out/', 'file="out/wide/')
for old,new in [('7600','6C00'),('7800','FA00'),('7a00','FC00'),('7D00','0900')]:
    assert 'start=$'+old in layout
    layout=layout.replace('start=$'+old, 'start=$'+new)
(alt/'wide.cfg').write_text(layout)
subprocess.run(['cl65','-t','none','-C',str(alt/'wide.cfg'),'--asm-define',
                'TIMER='+os.environ.get('TIMER','0'),'--cpu','65c02','-o',str(alt/'kernel'),
                *[n+'.o' for n in 'clock kernel process memory v7 tty shell net ip transfer nfs'.split()],
                'hw.s','u2.s'], check=True)
patch=bytearray()
def compare(name,base,start=0,size=None):
    a=(out/name).read_bytes()
    b=(alt/name).read_bytes()
    assert len(a)==len(b)
    for i in range(size if size else len(a)):
        delta=a[start+i]^b[start+i]
        if delta:
            patch.extend(struct.pack('<HB',base+i,delta))
    print(name,len(patch))
compare('kernel',0x1000)
compare('CLOCK',0xd000)
labels={line.split()[2]:int(line.split()[1],16) for line in (out/'labels').read_text().splitlines() if line.startswith('al ')}
# Place reverse fixups in the live gate. The temporary full list is
# consumed before the relocated DMA buffer is used.
gate=bytearray((out/'X20').read_bytes())
at=labels['.reverse20']-0x6b00
assert 0 <= at <= 193 and len(gate)<=512 and len(patch)<=60
gate[at:at+len(patch)]=patch
(out/'X20').write_bytes(gate)
for area,base in [('RTCIO',0xfa00),('FD',0xfc00)]:
    compare('INIT',base,labels['.__'+area+'_LOAD__']-0x9600,labels['.__'+area+'_SIZE__'])
fill=(out/'Z20').read_bytes()
assert len(patch)<=252 and len(fill)<=256
(out/'fix').write_bytes(patch.ljust(256,b'\0')+fill)
