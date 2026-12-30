; Exercise the same supervisor as GNU Bash with a minimal guest.
        lda #42
        sta $d100
        sta $4000
        brk
        .byte 2
        cmp #0
        beq child
        cmp #255
        beq failed
        sta $9f04
        stz $9f05
        brk
        .byte 7
        cmp #255
        beq failed
        lda $9f04
        cmp #37
        bne failed
        lda $4000
        cmp #42
        bne failed
        lda $d100
        cmp #42
        bne failed
        ldx #endmsg-msg-1
:       lda msg,x
        sta $9f80,x
        dex
        bpl :-
        lda #1
        sta $9f04
        lda #endmsg-msg
        sta $9f05
        brk
        .byte 4
        lda #0
        bra leave
child:  lda $4000
        cmp #42
        bne failed
        lda $d100
        cmp #42
        bne failed
        inc $4000
        inc $d100
        lda #37
        bra leave
failed: lda #1
leave:  sta $9f04
        brk
        .byte 60
msg:    .byte "Guest fork OK",10
endmsg:
