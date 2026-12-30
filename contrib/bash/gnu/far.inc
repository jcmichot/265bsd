; The language-card snapshot occupies $2000..$4fff. Keep the two
; Readline pages private to this process, including across fork.
.res $a40-(*-launchStart),0
copyFar:
        stz $72
        lda #$60
        sta $73
:       lda shadow
        sta $c073
        jsr readPage
        lda childLC
        jsr writePage
        inc $73
        lda $73
        cmp #$62
        bne :-
        rts
farAccess:
        lda $9f05
        and #$fe
        cmp #$60
        bne badFar
        lda $9f05
        sta $73
        stz $72
        lda shadow
        sta $c073
        ldx $9f04
        lda request
        cmp #117
        beq putFar
        jsr readPage
        ldx $9f04
        lda $8b00,x
        sta $9f80
        bra doneFar
putFar: stz $c005
        ; Install the read trampoline even before the first snapshot.
        ldy #0
:       lda $9a00,y
        sta $9a00,y
        iny
        bne :-
        txa
        tay
        lda $9f80
        sta ($72),y
        stz $c004
doneFar:stz $c073
        lda #0
        rts
badFar: lda #255
        rts
