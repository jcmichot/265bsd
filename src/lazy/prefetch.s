; Always use whole cache windows. Replace the sub-window comparator.
.setcpu "65C02"
.org $1981
file:   jsr $53ab
done:   stz $f8e3
        stz $f8e4
        jmp finish
.res $198e-*, $ea
.org $67a2
        clc
        adc $68f2
        sta $f8e3
        pha
        txa
        adc $68f3
        sta $f8e4
        lda $68f1
        cmp #21
        pla
        bcc raw
        jmp file
raw:    lda #1
        jsr $53e9
        jmp done
.assert * = $67c4,error,"failure target"
        lda #0
finish: ldx #128
        stx $6639
        ldx #0
        tay
        rts
.assert * = $67cf,error,"gate size"
