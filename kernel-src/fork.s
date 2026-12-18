.setcpu "65C02"
.segment "CODE"
; Le fils reprend à la même adresse avec A=0, le père reçoit le PID 2.
        brk
        .byte 2
        cmp #0
        beq child
        lda #'P'
        jsr $0300
        brk
        .byte 0
        lda #'!'
        jsr $0300
        brk
        .byte 1
child:  ldy #50
delay:  ldx #0
:       dex
        bne :-
        dey
        bne delay
        lda #'C'
        jsr $0300
        brk
        .byte 1
