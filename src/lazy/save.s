.include "symbols.inc"
.org $6988
        tsx
        stx stack
        lda $65c9
        ora $65ca
        bne back
        lda $c000
        cmp #154
        bne :+
        bit $c010
        lda current
        and #7
        sta current
:       lda current
        and #7
        tax
        bne selected
        ldx #0
:       lda occupied
        and bits,x
        beq found
        inx
        cpx #4
        bne :-
back:   ply
        plx
        pla
        rti
selected:
        dex
found:  stx slot
        lda lo,x
        sta $46
        lda hi,x
        sta $47
        lda #2
        sta $42
        stz $44
        clc
        lda $46
        adc #3
        sta $46
        bcc :+
        inc $47
:       lda call+2
        dec
        dec
        sta $45
:       jsr write
        bne back
        lda $45
        cmp #$c0
        bne :-
        ldx #0
:       .repeat 6,I
        lda $a00+256*I,x
        sta $8400+256*I,x
        .endrepeat
        inx
        bne :-
; Stage the user stack and command line after preserving scratch.
        ldx #0
:       lda $100,x
        sta $8100,x
        lda $edc0,x
        sta $8200,x
        lda $f3cb,x
        sta $8300,x
        inx
        bne :-
        ldx #31
:       lda $80,x
        sta $8000,x
        lda $ee60,x
        sta $8040,x
        dex
        bpl :-
        lda stack
        sta $8020
        lda active
        sta $8021
        lda $6520
        sta $8022
        lda $6521
        sta $8023
        lda $efec
        sta $8024
        ldx #3
:       lda $64a0,x
        sta $8025,x
        dex
        bpl :-
        lda #$80
        sta $45
        jsr write
        bne failed
        jsr write
        bne failed
        ldx slot
        lda lo,x
        sta $46
        lda hi,x
        sta $47
        lda #$84
        sta $45
:       jsr write
        bne failed
        lda $45
        cmp #$8a
        bne :-
        ldx slot
        lda bits,x
        tsb occupied
        trb wide
        ldy call+2
        cpy #$70
        bne :+
        tsb wide
:       trb running
        bit current
        bpl notify
        tsb running
        bra finish
notify: lda #<msg
        ldx #>msg
        jsr $123a
        bra finish
failed: lda #'!'
        jsr $1023
finish: lda slo
        sta $80
        lda shi
        sta $81
        ldx active
        txs
        jsr cleanup
        cli
        lda #0
        rts
write:  jsr $47e9
        inc $46
        bne :+
        inc $47
:       inc $45
        inc $45
        cmp #0
        rts
msg:    .byte "^Z",10,0
stack:  .byte 0
slot:   .byte 0
table
.assert * <= $6b00,error,"save overflow"
