; Native guest. Repeat the same two-component pathname without shell traffic.
.setcpu "65C02"
.segment "CODE"
        lda #8
        sta rounds
again:  ldx #9
:       lda path,x
        sta $9f10,x
        dex
        bpl :-
        stz $9f04
open:   brk
        .byte 5
        cmp #255
        beq fail
        sta $9f04
        brk
        .byte 6
        cmp #0
        bne fail
        stz $9f04
stat:   brk
        .byte 91
        cmp #0
        bne fail
        lda $9f82
        cmp #4
        bne fail
        dec rounds
        bne again
        lda #'Y'
        bra stop
fail:   lda #'N'
stop:   jsr $0300
        brk
        .byte 1
path:   .asciiz "/etc/motd"
rounds: .byte 0
