; cc65 65C02 integer multiply for Hack. ptr4 holds the byte multiplier.
; The normal entry pops the other factor. The alternate entry already
; has it in ptr1. Both return the low product word in A/X with Y zero.
.export mul8x16, mul8x16a
.import popptr1
.importzp ptr1, ptr4
.segment "FAST"
.export tosmula0, tosumula0
tosmula0:
tosumula0:
        sta ptr4
mul8x16:
        jsr popptr1
mul8x16a:
        lda #0
        ldx ptr1+1
        bne wide
        ; Each bit contributes to the high byte before shifting right.
        ; The carry from ADC supplies the ninth bit of that sum.
        lsr ptr4
        .repeat 8
        bcc :+
        clc
        adc ptr1
:       ror a
        ror ptr4
        .endrepeat
        tax
        lda ptr4
        ldy #0
        rts
wide:   ; Shift the multiplicand left, terminating at the last set bit.
        stz ptr4+1
again:  lsr ptr4
        bcc shift
        clc
        adc ptr1
        tax
        lda ptr4+1
        adc ptr1+1
        sta ptr4+1
        txa
shift:  ldy ptr4
        beq done
        asl ptr1
        rol ptr1+1
        bra again
done:   ldx ptr4+1
        rts
