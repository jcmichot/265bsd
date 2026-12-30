.include "symbols.inc"
.org $7000
        lda request
        stz request
        sta op
        cmp #0
        beq invalid
        cmp #'j'
        beq list
        cmp #'r'
        beq rotate
        ldx choice
        bne specific
        ldx #4
:       lda bits-1,x
        and occupied
        bne specific
        dex
        bne :-
invalid:lda #<bad
        ldx #>bad
        jsr $123a
        lda #1
        rts
rotate: ldx cursor
:       inx
        txa
        and #3
        tax
        lda bits,x
        and running
        beq :-
        stx cursor
        inx
specific:
        dex
        cpx #4
        bcs invalid
        lda bits,x
        and occupied
        beq invalid
        jsr inspect
        bne denied
        lda op
        cmp #'b'
        bne launch
        lda bits,x
        tsb running
        bra done
denied: lda bits,x
        trb running
        bra invalid
list:   ldx #0
next:   lda bits,x
        and occupied
        beq skip
        jsr inspect
        bne skip
        phx
        lda #'['
        jsr $1023
        pla
        pha
        clc
        adc #'1'
        jsr $1023
        plx
        phx
        lda bits,x
        and running
        beq :+
        lda #<run
        ldx #>run
        bra :++
:       lda #<stopped
        ldx #>stopped
:       jsr $123a
        lda #<$c00
        ldx #>$c00
        jsr $123a
        lda #10
        jsr $1023
        plx
skip:   inx
        cpx #4
        bne next
done:   lda #0
        rts
        ; Commit only after selecting the right X80 entry point.
launch: sei
        txa
        inc
        ldy op
        cpy #'r'
        bne :+
        ora #128
        dec $65c7
        dec $65c7
:       sta current
        lda bits,x
        and wide
        beq :+
        jmp resume
:
        lda current
        sta choice
        ldx #7
:       lda classic,x
        sta $edc0,x
        dex
        bpl :-
        lda #115
        sta request
        lda #<$edc0
        sta $64a0
        lda #>$edc0
        sta $64a1
        lda #7
        sta $f0ae
        cli
        bra done
inspect:
        phx
        lda lo,x
        clc
        adc #36
        sta $46
        lda hi,x
        adc #0
        sta $47
        lda bits,x
        and wide
        beq :+
        lda $46
        clc
        adc #8
        sta $46
        bcc :+
        inc $47
:       lda #1
        sta $42
        stz $44
        lda #$a
        sta $45
        jsr $47e9
        cmp #0
        bne err
        inc $46
        bne :+
        inc $47
:       lda #$c
        sta $45
        jsr $47e9
        cmp #0
        bne err
        lda $a24
        cmp $efec
        bne err
        ldx #31
:       lda $ee60,x
        cmp $a40,x
        bne err
        dex
        bpl :-
        lda $6520
        cmp $a22
        bne err
        lda $6521
        cmp $a23
        bne err
        plx
        lda #0
        rts
err:    plx
        lda #1
        rts
table
op:     .byte 0
bad:    .byte "job unavailable here",10,0
run:    .asciiz "] Running "
stopped:.asciiz "] Stopped "
classic:.asciiz "/lib/xs"
resume: lda #<restore
        ldx #>restore
        jsr fetch
        beq :+
        cli
        rts
:       jmp $6900
