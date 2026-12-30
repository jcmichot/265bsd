; Native PCC ABI, relocatable routines. The kernel owns cursor state.
.ifdef FN_ioctl
        cpx #0
        bne invalid
        cmp #3
        bcs invalid
        tsx
        lda $0103,x
        cmp #$68
        bne invalid
        lda $0104,x
        cmp #$74
        bne invalid
        lda $0105,x
        sta $28
        lda $0106,x
        sta $29
        cmp #1
        bne :+
        lda $28
        cmp #$f9
        bcs invalid
        txa
        clc
        adc #7
        bcs invalid
        cmp $28
        bcc query
        bra invalid
:       cmp #$80
        bcc invalid
        cmp #$9f
        bcs invalid
        cmp #$9e
        bne query
        lda $28
        cmp #$f9
        bcs invalid
query:  stz $9f04
        brk
        .byte 54
        ldy #7
        lda #0
:       sta ($28),y
        dey
        bpl :-
        lda $9f81
        sta ($28)
        ldy #2
        lda $9f80
        sta ($28),y
        lda #0
        tax
        rts
invalid:lda #255
        tax
        rts
.endif
.if .defined(FN_ttycols) .or .defined(FN_ttylines)
        stz $9f04
        brk
        .byte 54
.ifdef FN_ttycols
        lda $9f80
.else
        lda $9f81
.endif
        ldx #0
        rts
.endif
.if .defined(FN_clear) .or .defined(FN_erase) .or .defined(FN_initscr)
        lda #6
        sta $9f04
        brk
        .byte 65
.ifdef FN_initscr
        lda #1
.endif
        ldx #0
        rts
.endif
.ifdef FN_move
        cpx #0
        bne bad
        sta $9f80
        tsx
        lda $0104,x
        bne bad
        lda $0103,x
        sta $9f81
        lda #1
        sta $9f04
        brk
        .byte 54
        tax
        rts
bad:    lda #255
        tax
        rts
.endif
.ifdef FN_getch
        lda #4
        sta $9f04
        syscall 65
.endif
.ifdef FN_addch
        jsr PCCOUT
        lda #0
        tax
        rts
.endif
.ifdef FN_addstr
        sta $28
        stx $29
loop:   lda ($28)
        beq done
        jsr PCCOUT
        inc $28
        bne loop
        inc $29
        bra loop
done:   tax
        rts
.endif
.if .defined(FN_refresh) .or .defined(FN_endwin)
        ; Each write is already visible. No buffered update to flush.
        lda #0
        tax
        rts
.endif
