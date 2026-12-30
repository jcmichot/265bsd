; READLINE directory loop. Network entries use ffff for a continuing
; fragment, fffe for the last, fffd for EOF. Never offer a partial name.
.setcpu "65C02"
.org $882c
rec=$a120
name=$a200
total=$a146
next=$88d0
        lda rec+1
        cmp #$ff
        bne local
        lda rec
        cmp #$fd
        bcc local
        bne fragment
        jmp $88e0
fragment:
        ldy #2
        lda ($80),y
        iny
        ora ($80),y
        bne :+
        stz total
:       ldx total
        ldy #0
:       lda rec+2,y
        cpx #155
        bcs full
        sta name,x
        inx
full:
        iny
        cpy #14
        bne :-
        stz name,x
        stx total
        lda rec
        cmp #$ff
        beq skip
        stz total
        cpx #155
        bcs skip
        lda #0
        ldx #$a2
        jsr $600e
        lda #0
        bra offer
skip:   bra next
local:  lda rec
        ora rec+1
        beq skip
        stz rec+16
mode:   lda $6524
        sta $88
        lda $6525
        sta $89
        ldy #10
        lda ($88),y
        sta $65c2
        iny
        lda ($88),y
        sta $65c3
        ldy #11
        lda ($80),y
        cmp #$40
        lda rec+1
        bcc :+
        ora #$40
:       tax
        lda rec
        jsr $65c1
        ldy #12
        and #$49
        bne :+
        lda ($80),y
        bne skip
:       txa
        and #$40
        pha
        jsr $6033
        pla
offer:  ldx #0
        jsr $868d
        bra next
