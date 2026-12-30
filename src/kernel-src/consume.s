; Vérifie chaque octet reçu sur stdin et la fin de flux.
.setcpu "65C02"
.segment "CODE"
        stz $9f04
        lda #128
        sta $9f05
again:  brk
        .byte 3
        cmp #0
        beq eof
        cmp #128
        bne end
        ldx #127
:       txa
        cmp $9f80,x
        bne end
        dex
        bpl :-
        inc blocks
        bra again
eof:    lda blocks
        cmp #16
        bne end
        lda #1
        sta $9f04
        lda #9
        sta $9f05
        ldx #8
:       lda message,x
        sta $9f80,x
        dex
        bpl :-
        brk
        .byte 4
end:    brk
        .byte 1
message: .byte "STREAM OK"
blocks: .byte 0
