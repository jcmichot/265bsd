"""MOS-specific fallthroughs. Use actual A/X results instead of spilling
to the nonvolatile register bank on every return."""
from pathlib import Path
import re
p=Path('out/v7.s')
s=p.read_text()
a=s.index('\nmap5:')
t=re.sub(r';[^\n]*','',s[a:])
t='\n'.join(' '.join(l.split()) if ':' in l else '    '+' '.join(l.split()) for l in t.splitlines() if l.strip())+'\n'
def replace(old,new):
    global t
    assert old in t,old
    t=t.replace(old,new)
replace('    ldx saved5+0\n    phx\n','')
replace('    stz saved5+0\n','')
replace('    jsr valid5\n    sta saved5+0\n    bra coreBB0_7','    jmp valid5')
t=t[:t.index('coreBB0_6:')]+'coreBB0_6:\n    jmp zero5\n'+t[t.index('transfer5:'):]
t=t[:t.index('coreBB1_6:')]+'''coreBB1_6:
coreBB1_7:
    jmp zero5
'''+t[t.index('coreBB1_8:'):]
t=t[:t.index('coreBB1_32:')]+'''coreBB1_32:
    lda put5
    beq finished5
    lda done5
    ora done5+1
    beq finished5
    jsr commit5
    tax
    beq failed5
finished5:
    lda done5
    ldx done5+1
    rts
failed5:
    jmp zero5
'''+t[t.index('coreBB1_37:'):]
t=t[:t.index('coreBB1_41:')]+t[t.index('coreBB1_42:'):]
t=t[:t.index('coreBB1_45:')]+'''coreBB1_45:
    lda left5+1
    cmp #4
    bcs coreBB1_50
'''+t[t.index('coreBB1_48:'):]
t=re.sub(r'    jsr depth5\n    tax','    lda depth',t)
t=re.sub(r'    jsr full5\n    tax','    lda count5+1\n    cmp #2',t)
# full5() returns true on equality, not on inequality.
t=re.sub(r'(cmp #2\n    )b(eq|ne)',lambda m:m[1]+('bne' if m[2]=='eq' else 'beq'),t)
for cond,inv in [('beq','bne'),('bne','beq')]:
    t=re.sub('    '+cond+r' (coreBB\w+)\n    jmp (coreBB\w+)\n\1:',lambda m:'    j'+inv[1:]+' '+m[2]+'\n'+m[1]+':',t)
assert 'saved5' not in t
s=s[:a]+t
s=s.replace('saved5: .res 1','').replace('depth5:\n    lda depth\n    rts','').replace('full5:\n    lda count5+1\n    lsr\n    rts','')
p.write_text(s)
# Move the cold write checks next to their callers. A full cached write
# and streaming read have already passed the same size and drive checks.
s=p.read_text()
a=s.index('coreBB1_37:')
b=s.index('coreBB1_42:',a)
c=s.index('coreBB1_44:',b)
d=s.index('coreBB1_45:',c)
checks=s[a:b].replace('jmp coreBB1_9','bra coreBB1_9')
store=s[c:d].replace('jmp coreBB1_19','bra coreBB1_19')
s=s[:a]+s[d:]
s=s.replace('    jeq coreBB1_37','    bne coreBB1_6\n'+checks)
a=s.index('coreBB1_27:')
b=s.index('coreBB1_28:',a)
s=s[:a]+store+s[b:]
s=s.replace('coreBB1_27','coreBB1_28')
for name in ['load5','range5','prepare5','mapping5','temporary5','room5','directory5','locate5','allocate5','descend5']:
    s=s.replace('jsr '+name+'\n    tax\n','jsr '+name+'\n')
# Private helpers returning a byte above leave Z set iff A == 0.
for symbol in ['left5','slot5']:
    s=re.sub(r'    ldx '+symbol+r'\n    ldy '+symbol+r'\+1\n    bne coreBB1_\d+\n    txa\n', '    lda '+symbol+'\n    ora '+symbol+'+1\n',s)
s=s.replace('    ldx left5\n    ldy left5+1\n    jeq coreBB1_31','    lda left5\n    ora left5+1\n    jeq coreBB1_32')
s=s[:s.index('coreBB1_31:')]+s[s.index('coreBB1_32:'):]
p.write_text(s)
