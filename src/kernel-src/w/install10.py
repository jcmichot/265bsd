"""Insert ABI-specific fast paths before cc65 tail merging and relaxation."""
from pathlib import Path
p=Path('out/process.s')
s=p.read_text()
assert s.count('jsr\t_dispatchCall')==1
a=s.index('LBB0_8:',s.index('.proc\t_service:'))
b=s.index('.endproc',a)
s=s[:a]+'''LBB0_8:
    ; Caller is installed. Preserve the regular stream implementation,
    ; including blocking, file offsets, tty semantics and V7 permissions.
    lda $9f02
    dec
    lsr
    cmp #1
    beq stream10
    jsr _dispatchCall
    bra LBB0_7
stream10:
    lda $9f04
    cmp #8
    bcs invalid10
    lda _pid
    jsr outlinedPROC11626_50
    lda (ptr1),y
    beq invalid10
    jsr outlinedPROC11626_319
    jsr pushax
    lda $9f02
    and #1
    eor #1
    jsr _stream
    bra LBB0_7
invalid10:
    lda #255
    bra LBB0_7
'''+s[b:]
# Only service calls dispatchCall. Remove the now unreachable branch.
a=s.index('L140A:')
b=s.index('L0788:',a)
s=s[:a]+'''L140A:
    lda $9f04
    cmp #8
    bcs L13C7
    lda _pid
    jsr outlinedPROC11626_50
    lda (ptr1),y
    beq L13C7
    lda $9f02
    cmp #6
    beq L0788
    cmp #41
    beq L079C
    cmp #90
    beq L079C
    cmp #19
    bne L13C7
    jsr outlinedPROC11626_319
    jsr stax0sp
    bra L0790
'''+s[b:]
# Both memoryGate and faultReport restore PROC before returning.
a=s.index('.proc\t_checked:')
b=s.index('.endproc',a)
s=s[:a]+'''.segment "PROC"
.proc _checked
    lda #0
    ldx $9f02
    cpx #70
    bne saved10
    jsr _memoryGate
saved10:
    pha
    lda $e0f3
    beq exit10
    jsr _faultReport
    stz $e0f3
    cmp #0
    beq exit10
    ply
    pha
    lda _pid
    jsr pusha
    pla
    jmp _signalTask
exit10:
    lda $9f02
    cmp #60
    bne result10
    lda _pid
    jsr pusha
    lda $9f04
    jsr _finish
result10:
    pla
    rts
'''+s[b:]
p.write_text(s)
# Reserve a direct block without writing it twice. Only transfer5 has
# a private hotNode and an immediately following verified data write.
p=Path('out/v7.s')
s=p.read_text()
a=s.index('allocate5:')
b=s.index('    sta block5',a)
s=s[:a]+'''allocate5:
    lda depth
    ; A short multi-block transfer may commit earlier successful chunks.
    ; Never defer when such a partial commit could expose this pointer.
    ora done5
    ora done5+1
    ora _second
    ora _hotNode+51
    bne regular10
    lda node5
    cmp #<_hotNode
    bne regular10
    lda node5+1
    cmp #>_hotNode
    bne regular10
    lda #1
    jsr reserve10
    bra allocated10
regular10:
    jsr _allocblk
allocated10:
'''+s[b:]
a=s.index('\n_allocblk:')
b=s.index('indirect6:',a)
t=s[a:b]
t=t.replace('_allocblk:', '''.segment "BSS"
defer10: .res 1
.segment "CODE"
_allocblk:
    lda #0
reserve10:
    sta defer10''')
assert 'jsr _syncblk' in t
t=t.replace('jsr _syncblk','''lda defer10
    bne initialized10
    jsr _syncblk''').replace('    lda fresh6','initialized10:\n    lda fresh6',1)
p.write_text(s[:a]+t+s[b:])
