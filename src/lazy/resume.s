.include "symbols.inc"
.org $6900
        sei
        lda current
        and #7
        dec
        tax
        lda lo,x
        sta $46
        lda hi,x
        sta $47
        ldy #3
:       jsr advance
        dey
        bne :-
        lda call+2
        cmp #$80
        bne wideEntry
        ; Keep the current kernel frame above the software stack.
        lda #$e
        sta $45
        jsr read
        ldx #0
:       lda $e00,x
        sta $7e00,x
        inx
        bne :-
:       cpx slo
        beq :+
        lda $f00,x
        sta $7f00,x
        inx
        bra :-
:       lda #$80
        bra start
wideEntry:
        dec
        dec
start:  sta $45
:       jsr read
        lda $45
        cmp #$c0
        bne :-
        lda #$a
        sta $45
        jsr read
        jsr read
        ldx #0
:       lda $c00,x
        sta $edc0,x
        lda $d00,x
        sta $f3cb,x
        inx
        bne :-
        ldx #3
:       lda $a25,x
        sta $64a0,x
        dex
        bpl :-
        lda $a20
        sta stack
        lda current
        and #7
        dec
        tax
        lda lo,x
        sta $46
        lda hi,x
        sta $47
        lda bits,x
        trb occupied
        trb running
        jmp stage
.res $6a00-*,0
stage:  ldx #0
:       lda $b00,x
        sta $6900,x
        inx
        bne :-
        ldx #31
:       lda $a00,x
        sta $80,x
        dex
        bpl :-
        lda #$a
        sta $45
        jsr read
        jsr read
        jsr read
        lda $3e7
        sta tick
        ldx active
:       lda $6900,x
        sta $100,x
        dex
        cpx stack
        bne :-
        txs
        ply
        plx
        pla
        rti
read:   jsr $47e9
        cmp #0
        bne error
        inc $45
        inc $45
advance:inc $46
        bne :+
        inc $47
:       rts
error:  ldx active
        txs
        jsr cleanup
        cli
        lda #1
        rts
stack:  .byte 0
table
.assert * <= $6b00,error,"resume overflow"
