; The last 76 bytes of READLINE run only at an empty local prompt.
; The IRQ handlers account time. Never enter V7 or a driver from an IRQ.
.setcpu "65C02"
.org $99b4
        lda $68da
        beq normal
        lda $edc0
        ora $e062
        bne normal
        inc $0311
wait:   bit $c000
        bmi normal
        ; Compare modular IRQ page counters, with a bounded horizon.
        sec
        lda $03e7
        sbc $68db
        lda $03e8
        sbc $68dc
        bmi wait
        stz $0311
        ; Leave basicInput's ten-byte frame and both return addresses.
        ldy #10
        jsr $58f1
        pla
        pla
        pla
        pla
        pla
        pla
        lda #$20
        pha
        lda #$8d
        pha
        lda #<client
        ldx #>client
        jsr $600e
        lda #$c0
        ldx #$ed
        jmp $1a3a
normal: jmp $4698
client = $03d7
