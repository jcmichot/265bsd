.setcpu "65C02"
.org $4222
; Partial V7 sector. Set up source and destination once in the
; appropriate direction instead of exchanging both pointers afterwards.
        ldx #0
        lda $6650
        bne :+
        ldx #2
:       lda $6648
        sta $88,x
        lda $6649
        sta $89,x
        txa
        eor #2
        tax
        lda $664a
        sta $88,x
        lda $664b
        and #1
        clc
        adc #$69
        sta $89,x
; Reuse memcpy_upwards with a dummy return pointer on the C stack.
        jsr $600e
        lda $6655
        sta $8c
        lda $6656
        sta $8d
        ldy #0
        jmp $5e2c
.res $425d-*, $ea
; A = physical bank. $70/$72 advance by two pages per sector.
; Restore IRQ state at each 512-byte boundary.
band:   pha
        ldx #12
        jsr $51b0
        pla
        pha
        jsr $4964
        pla
        ldx $73
        cpx #$bc
        bne band
        rts
