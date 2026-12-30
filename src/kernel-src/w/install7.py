"""Small resident W5100 accessors. Detection uses address() outside NET."""
from pathlib import Path
import subprocess
p=Path('out/net.s')
s=Path('ref/net.s').read_text()
for name,body in {
    'address':"""    pha
    txa
    jsr _sethigh
    pla
    jmp _setlow""",
    'rd':"""    cpx #$60
    bcc readPort
    cpx #$80
    bcs readPort
    inc _counters+20
    bne readPort
    inc _counters+21
    bne readPort
    inc _counters+22
    bne readPort
    inc _counters+23
readPort:
    jsr _address
    jmp _dataread"""
}.items():
    a=s.index('.proc\t_'+name+':')
    b=s.index('.endproc',a)
    s=s[:a]+'.proc _'+name+'\n'+body+'\n'+s[b:]
p.write_text(s)
subprocess.run(['ca65','-t','none','--cpu','65c02','-o','net.o',str(p)],check=True)
