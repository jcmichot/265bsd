"""Move touch to EXSYS and avoid rereading a validated root inode."""
from pathlib import Path
p=Path('out/process.s')
s=p.read_text()
a=s.index('L05F0:')
b=s.index('L13D9:',a)
assert '_validPath' in s[a:b] and 'L05F4:' in s[a:b]
s=s[:a]+'''L05F0:
    lda #61
    jsr _extraCall
    jmp incsp7
'''+s[b:]
a=s.index('jsr     pusha',s.index('.proc\t_extraBody:'))
s=s[:a]+'''cmp #61
    bne other11
    ; No PROC call while this overlay is active. validPath lives in GUARD.
    jsr _validPath
    tax
    beq invalid11
    ldy #2
    jsr vector11
    lda #$10
    ldx #$9f
    jsr jmpvec
    cpx #0
    bne success11
    cmp #0
    bne success11
    lda #$10
    ldx #$9f
    jsr pushax
    ldy #4
    jsr vector11
    lda #0
    jsr jmpvec
    cpx #0
    bne success11
    cmp #0
    beq invalid11
success11:
    lda #0
    rts
invalid11:
    lda #255
    rts
vector11:
    lda _fs
    sta ptr1
    lda _fs+1
    sta ptr1+1
    lda (ptr1),y
    sta jmpvec+1
    iny
    lda (ptr1),y
    sta jmpvec+2
    rts
other11:
    '''+s[a:]
p.write_text(s)
p=Path('out/v7.s')
s=p.read_text()
# Only the hot root inode can satisfy size, never secondary or uncached I/O.
s+="""
.segment "CODE"
.export sizeAddress11
sizeAddress11:
    ldy _hotIno
    bne compare11
    ldy _hotIno+1
    beq cold11
compare11:
    cmp _hotIno
    bne cold11
    cpx _hotIno+1
    bne cold11
    ldy _second
    bne cold11
    ldy _noCache
    bne cold11
    lda #<_hotNode
    ldx #>_hotNode
    rts
cold11:
    jmp _inodeAddress
"""
# Stamp before comparing. Changed bytes below the first difference are
# written normally. An identical record needs no additional sector write.
a=s.index('writeLoop:',s.index('.proc _inode'))
s=s[:a]+'''same11:
    lda (ptr1),y
    cmp (ptr2),y
    bne writeLoop
    dey
    bpl same11
    bra bridgeBB1_8
'''+s[a:]
p.write_text(s)
# For sub-page executables, clear the ten complete prefix pages with
# indexed stores instead of the slower (ptr),Y loop. Keep the low-byte
# remainder on the hardware stack, as in clearImage5.
p=Path('out/process.s')
s=p.read_text()
a=s.index('    lda #0\n    cmp ptr1\n    lda #$8b',s.index('clearTail5:'))
s=s[:a]+'''    lda ptr1+1
    cmp #$80
    bne normal11
    ldx #0
prefix11:
    .repeat 10,I
    stz $8100+256*I,x
    .endrepeat
    inx
    bne prefix11
    lda #0
    cmp ptr1
    lda #$81
    bra length11
normal11:
'''+s[a:]
s=s.replace('    bcs shortClear5','    bcc :+\n    jmp shortClear5\n:',1)
s=s.replace('    lda #$8b\n    sbc ptr1+1','    lda #$8b\nlength11:\n    sbc ptr1+1',1)
p.write_text(s)
