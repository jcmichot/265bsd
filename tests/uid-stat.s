; Native 65C02 probe. The first file denies its owner, even though
; other has read permission. The second grants supplementary group 100.
.setcpu "65C02"
.segment "CODE"
.macro expect value
        cmp #value
        beq :+
        jmp fail
:
.endmacro
.macro call number
        brk
        .byte number
.endmacro
        ldx #9
:       lda path,x
        sta $9f10,x
        dex
        bpl :-
        stz $9f04
        call 5
        expect 255
        lda #'B'
        sta $9f18
        stz $9f04
        call 5
        expect 3
        sta $9f05
        lda #1
        sta $9f04
        call 91
        expect 0
        jsr fields
        stz $9f04
        call 91
        expect 0
        jsr fields
        lda #3
        sta $9f04
        call 6
        expect 0
        ldx #0
:       lda msg,x
        beq done
        phx
        jsr $0300
        plx
        inx
        bra :-
done:   call 1
fields: lda $9f86
        expect 1
        lda $9f88
        expect 1
        lda $9f89
        expect 2
        lda $9f8a
        expect 100
        lda $9f8b
        expect 0
        lda $9f8e
        expect 1
        lda $9f8f
        expect 2
        lda $9f90
        ora $9f91
        expect 0
        rts
fail:   lda #'!'
        jsr $0300
        call 1
path:   .asciiz "/home/idA"
msg:    .asciiz "STAT-OK"
