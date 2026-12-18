; Fournit seize blocs identiques sur stdout, soit 2048 octets.
.setcpu "65C02"
.segment "CODE"
        lda #1
        sta $9f04
        lda #128
        sta $9f05
        ldx #127
:       txa
        sta $9f80,x
        dex
        bpl :-
again:  brk
        .byte 4
        cmp #128
        bne end
        dec remaining
        bne again
end:    brk
        .byte 1
remaining: .byte 16
