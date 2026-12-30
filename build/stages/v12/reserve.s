; Split grouped appends at a low-byte rollover as well as a refill.
; Leave the sentinel available. A short group is still useful.
.setcpu "65C02"
.org $564b
credit=$68b6
count=$f6e9
free=$f887
        lda credit
        beq plan
        dec credit
        rts
plan:   lda $665c
        beq single
        jsr $554b
        cmp #11
        bcs single
        jsr $68b8
        cmp free
        bcc fits
        lda free
fits:   dec
        bmi single
        sta credit
        ldx count
        phx
        ldy free
        phy
        tax
        beq write
:       dec count
        dec free
        dex
        bne :-
write:  jsr $2d15
        ply
        sty free
        plx
        stx count
        rts
single: jmp $2d15
