.include "symbols.inc"
line=$edc0
.org $8c91
idle:   lda running
        beq key
        lda line
        bne key
        bit $c000
        bmi key
        lda #'r'
        jsr dispatch
        jmp $9879
key:    jsr $99b4
        jmp $944b
ck: .asciiz "xj"
parse: lda line+3
        cmp #37
        bne :+
        lda line+4
:
        and #15
        sta choice
        jmp number
.res $8cc3-*, $ea
.org $97e1
select: lda occupied
        beq done
        lda line
        cmp #'j'
        bne control
        ldx #4
:       lda line,x
        cmp suffix,x
        bne done
        dex
        bpl :-

        bra dispatch
control:cmp #'f'
        beq check
        cmp #'b'
        bne done
check:  ldx line+1
        cpx #'g'
        bne done
        ldx line+2
        beq dispatch
        cpx #32
        bne done
        jmp parse
number:
        lda line
        bra redirect
dispatch: stz choice
redirect: sta request
        ldx #2
:       lda ck,x
        sta line,x
        dex
        bpl :-
done:   rts
suffix: .asciiz "jobs"
.assert * <= $9833,error,"submit too long"
.res $9833-*, $ea
; The directory offset starts at zero and grows by 16 until bit 16.
.org $87cf
        ldy #4
        lda ($80),y
        beq :+
        jmp $88e0
submit: lda #10
        jsr $1023
        jsr select
        jmp $9879
:       bra $87e6
