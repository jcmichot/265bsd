"""Install LLVM control flow in the resident segment. Keep MOS nonvolatile
registers in private bytes, outside the cc65 zero page."""
from pathlib import Path
import re
p=Path('out/v7.s')
src=p.read_text()
asm=Path('w/core.s').read_text()
for name in ['map','transfer']:
    a=src.index('.proc\t_'+name+':')
    b=src.index('.endproc',a)
    src=src[:a]+src[b+8:]
src+='\n'+Path('w/core5.s').read_text()
for i,name in enumerate(['map5','transfer5']):
    code=asm.split('\n'+name+':',1)[1].split('.Lfunc_end',1)[0].replace('.LBB','coreBB')
    code=re.sub(r'\b(second|readOnly|streaming|noCache|cached|invalidateNames|readblk|syncblk)\b',r'_\1',code)
    for j in range(3):code=code.replace('__rc2'+str(j),'saved5+'+str(j))
    assert '__rc' not in code
    src+='\n'+name+':'+code
p.write_text(src)
# The private saved5 bytes never escape V7. Only map is nested, so
# preserve its accumulator across that call, not the top-level transfer.
s=p.read_text()
a=s.index('\ntransfer5:')
t=s[a:]
for i in range(3):
    t=t.replace(f'\tldx\tsaved5+{i}\n\tphx\n','').replace(f'\tply\n\tsty\tsaved5+{i}\n','')
t=t.replace('\tldx\t#2\n\tstx\tsaved5+1\n\tdex\n\tstx\tsaved5+2','')
t=t.replace('lda\tsaved5+1','lda #2').replace('lda\tsaved5+2','lda #1')
assert 'saved5+1' not in t and 'saved5+2' not in t
s=s[:a]+t
s=s.replace('saved5: .res 3','saved5: .res 1')
p.write_text(s)
# PROC. Inline 32-bit fork count and use a fixed-size copy for Task.
p=Path('out/process.s')
s=p.read_text()
a=s.index('L0639:')
b=s.index('jsr outlinedPROC11626_66',a)
assert 'resteax' in s[a:b]
s=s[:a]+'''L0639:
    inc _counters+36
    bne counted5
    inc _counters+37
    bne counted5
    inc _counters+38
    bne counted5
    inc _counters+39
counted5:
    '''+s[b:]
a=s.index('ldx     #$00',a)
b=s.index('jsr     _memcpy',a)+len('jsr     _memcpy')
assert '#$27' in s[a:b] and b-a<100
s=s[:a]+'''jsr popax
    sta ptr1
    stx ptr1+1
    jsr popax
    sta ptr2
    stx ptr2+1
    ldy #38
copyTask5:
    ; Task has exactly 39 bytes.
    .repeat 3
    lda (ptr1),y
    sta (ptr2),y
    dey
    .endrepeat
    bpl copyTask5'''+s[b:]
a=s.index('.proc\t_load:')
b=s.index('.endproc',a)
s=s[:a]+s[a:b].replace('jsr     __bzero','jsr clearImage5')+s[b:]
s+="""
.segment "PROC"
; A/X = size, destination on cc65 stack. Clear full pages in groups of sixteen.
clearImage5:
    pha
    phx
    jsr popax
    sta ptr1
    stx ptr1+1
    plx
    ldy #0
    lda #0
    cpx #0
    beq :++
:   .repeat 16
    sta (ptr1),y
    iny
    .endrepeat
    bne :-
    inc ptr1+1
    dex
    bne :-
:   plx
    beq :++
:   sta (ptr1),y
    iny
    dex
    bne :-
:   rts
"""
p.write_text(s)
# The startup clears BSS. Do not carry 78 bytes of path padding on disk.
p=Path('out/v7.s')
s=p.read_text()
a=s.index('_pathbuf:')
b=s.index('_fs:',a)
assert '.res\t78,$00' in s[a:b]
p.write_text(s[:a]+'.segment "BSS"\n_pathbuf: .res 80\n.segment "DATA"\n'+s[b:])
p=Path('out/kernel.s')
s=p.read_text()
a=s.index('jsr     decsp1',s.index('.proc\t_main:'))
p.write_text(s[:a]+'lda #47\n    sta _pathbuf\n    '+s[a:])
# Child pointer survives copyTask5. Reset fields in place (monitor.h)
# and directly index the parent and child arrays, 64 slots at most.
p=Path("out/process.s")
s=p.read_text()
a=s.index('    bpl copyTask5')+len('    bpl copyTask5')
b=s.index('L140F:',a)
assert 'L065A:' in s[a:b] and 'ldy     #$05' in s[a:b]
s=s[:a]+"""
    lda #0
    .repeat 5,I
    .if I = 0
    ldy #3
    .elseif I = 1
    ldy #21
    .elseif I = 3
    ldy #37
    .else
    iny
    .endif
    sta (ptr2),y
    .endrepeat
    lda _pid
    inc
    ldy #1
    sta (ptr2),y
    ldy #6
    lda (sp),y
    tax
    ldy _pid
    lda _groups,y
    sta _groups,x
    lda $031e,y
    sta $031e,x
    txa
    asl
    tax
    stz $7000,x
    stz $7001,x
    tya
    asl
    tay
    lda $6f80,y
    sta $6f80,x
    lda $6f81,y
    sta $6f81,x
    lda #0
    ldy #5
"""+s[b:]
# End addresses of the four clears are $9b00, $a000, $9d00, $a000.
# For long spans, zero their common 4 KiB and optional suffix in one
# indexed pass. Clear the leading partial range by the general loop.
a=s.index('    plx\n    ldy #0',s.index('clearImage5:'))
s=s[:a]+"""    lda ptr1+1
    cmp #$8b
    bcs shortClear5
    plx
    pla
    pha
    clc
    adc ptr1
    txa
    adc ptr1+1
    tax
    ldy #0
    lda #0
clearTail5:
    .repeat 16,I
    sta $8b00+256*I,y
    .endrepeat
    cpx #$9b
    beq nextByte5
    sta $9b00,y
    sta $9c00,y
    cpx #$9d
    beq nextByte5
    sta $9d00,y
    sta $9e00,y
    sta $9f00,y
nextByte5:
    iny
    bne clearTail5
    lda #0
    cmp ptr1
    lda #$8b
    sbc ptr1+1
    pha
shortClear5:
"""+s[a:]
p.write_text(s)
