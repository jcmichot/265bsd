; Démonstration fork, exec et wait avec le nom en $9f10.
.setcpu "65C02"
.segment "CODE"
        brk
        .byte 2
        cmp #0
        beq child
        brk
        .byte 7
        lda #'!'
        jsr $0300
        brk
        .byte 1
child:  ldx #5
:       lda name,x
        sta $9f10,x
        dex
        bpl :-
        brk
        .byte 11
        brk
        .byte 1
name:   .asciiz "hello"
