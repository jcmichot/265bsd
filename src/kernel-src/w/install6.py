"""Insert the three LLVM procedures after the WIP5 ABI passes."""
from pathlib import Path
import re
p=Path('out/v7.s')
s=p.read_text()
llvm=Path('w/tree.s').read_text()
s+='\n'+Path('w/tree6.s').read_text()
for name in ['allocblk','indirect','freeTree']:
    start=s.index('.proc\t_'+name+':')
    end=s.index('.endproc',start)
    s=s[:start]+s[end+8:]
    body=llvm.split('\n'+name+':',1)[1].split('.Lfunc_end',1)[0]
    assert '__rc' not in body
    body=body.replace('.LBB','treeBB')
    body=re.sub(r'\b(allocblk|syncblk|syncsuper)\b',r'_\1',body)
    s+='\n'+('_allocblk' if name=='allocblk' else name+'6')+':'+body
p.write_text(s)
# The child pointer is still live. The 8 descriptors at offsets 4..11
# refer to 32 entries of 8 bytes. No call may invalidate ptr2.
p=Path('out/process.s')
s=p.read_text()
a=s.index('    lda #0\n    ldy #5\nL140F:')
b=s.index('lda     (sp),y',s.index('L066C:',a))
s=s[:a]+'''    ldy #11
refLoop6:
    lda (ptr2),y
    cmp #3
    bcc skipRef6
    asl
    asl
    asl
    tax
    inc _table+1,x
skipRef6:
    dey
    cpy #3
    bne refLoop6
    ldy #6
    '''+s[b:]
p.write_text(s)
Path('swap65.inc').write_bytes(Path('w/swap6.inc').read_bytes())
# Assemble the three fork stages in order: reserve slot, materialize
# mapped parent if needed, choose direct inheritance or a private save.
a=s.index('lda     #<(_pages)',s.index('L1410:'))
b=s.index('L0639:',a)
assert 'L13DF:' in s[a:b] and 'jsr     _forkFlags' in s[a:b]
s=s[:a]+'''ldy #6
    lda (sp),y
    tax
    ldy _pid
    lda _pages,y
    sta _pages,x
    stz _mapped,x
    phx
    tya
    jsr _forkFlags
    plx
    sta _native,x
    ldy _pid
    lda _mapped,y
    beq forkReady6
    ldx #$80
forkPage6:
    phx
    lda #1
    jsr pusha
    ldy _pid
    lda _mapped,y
    jsr pusha
    pla
    pha
    jsr pusha
    plx
    phx
    lda #0
    jsr _auxblock
    plx
    inx
    inx
    cpx #$9e
    bne forkPage6
forkReady6:
    stz $9f03
    stz _inherit
    ldy #6
    lda _pid
    inc
    cmp (sp),y
    bne forkSave6
    inc _inherit
    bra L0639
forkSave6:
    lda #2
    jsr pusha
    ldy #7
    lda (sp),y
    jsr _swap
    tax
    jeq L13C7
'''+s[b:]
p.write_text(s)
# Keep the generated decisions, eliminate spills and return a word in AX.
s=Path('out/v7.s').read_text()
a=s.index('\n_allocblk:')
t=s[a:]
for name in ['candidate6','refill6','loadParent6','hasChildren6','scan6']:
    t=t.replace('jsr\t'+name+'\n\ttax','jsr\t'+name)
t=t.replace('ldy\t#0\n\ttax\n\tbeq\ttreeBB0_6','beq treeBB0_5')
a0=t.index('jsr\tsyncblk') if 'jsr\tsyncblk' in t else t.index('jsr\t_syncblk')
b0=t.index('indirect6:',a0)
t=t[:a0]+'''jsr _syncblk
    tax
    beq treeBB0_5
    lda fresh6
    ldx fresh6+1
    rts
treeBB0_5:
    jmp zero5
'''+t[b0:]
t=t.replace('jsr\tinstall6\n\ttay\n\tlda\t#0\n\ttax\n\tcpy\t#0\n\tbeq\ttreeBB1_2','jsr install6\n    tax\n    beq treeBB1_9')
t=t.replace('jsr\treleaseRoot6\n\trts','jmp releaseRoot6')
s=s[:a]+t
# Copy eight bytes per iteration. A short prefix aligns arbitrary lengths.
a=s.index('copyReady5:')
b=s.index('addCount5:',a)
s=s[:a]+'''copyReady5:
    ldx count5+1
    ldy #0
    lda #0
    sta tmp1
    cpx #0
    bne copyEight9
copyTail6:
    lda count5
    beq copied6
    sta tmp1
    and #7
    beq copyEight9
    sta tmp2
:   lda (ptr1),y
    sta (ptr2),y
    iny
    cpy tmp2
    bne :-
    cpy tmp1
    beq copied6
copyEight9:
    .repeat 8
    lda (ptr1),y
    sta (ptr2),y
    iny
    .endrepeat
    cpy tmp1
    bne copyEight9
    cpx #0
    beq copied6
    inc ptr1+1
    inc ptr2+1
    dex
    bne copyEight9
    bra copyTail6
copied6:
    rts
'''+s[b:]
Path('out/v7.s').write_text(s)
