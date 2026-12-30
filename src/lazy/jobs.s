; READLINE idle and submit hooks. The two bytes live in the padding
; before the resident network tag check. High bit means runnable.
.setcpu "65C02"
state=$503f
action=$5040
line=$edc0
.org $8c91
idle:   bit state
        bpl key
        lda line
        bne key
        bit $c000
        bmi key
        lda #'r'
        jsr dispatch
        jmp $9879
key:    jsr $99b4
        jmp $944b
ck:     .asciiz "/bin/cksum"
dd:     .asciiz "/bin/dd"
.res $8cc3-*, $ea
.org $97e1
select: lda state
        beq done
        lda line
        cmp #'j'
        bne control
        ldx #3
:       lda line+1,x
        cmp suffix,x
        bne done
        dex
        bpl :-
        lda #'j'
        bra dispatch
control:cmp #'f'
        beq check
        cmp #'b'
        bne done
check:  ldx line+1
        cpx #'g'
        bne done
        ldx line+2
        bne done
dispatch:
        sta action
        lda state
        lsr
        ldx #0
        bcc :+
        ldx #11
:       ldy #0
:       lda ck,x
        sta line,y
        php
        iny
        inx
        plp
        bne :-
done:   rts
suffix: .asciiz "obs"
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
