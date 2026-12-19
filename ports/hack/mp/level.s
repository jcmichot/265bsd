; Fastcall AX = scratch buffer, result AX = bytes produced/consumed.
; A record is (nonzero count, glyph, flags). Never cross the map end.
.importzp ptr1,ptr2,ptr3,tmp1,tmp2
.import _levl
.export _packmap,_unpackmap
.segment "CODE"
startmap:
        sta ptr2
        sta ptr3
        stx ptr2+1
        stx ptr3+1
        lda #<_levl
        sta ptr1
        lda #>_levl
        sta ptr1+1
        ldy #1
        rts
nexttile:
        clc
        lda ptr1
        adc #2
        sta ptr1
        bcc :+
        inc ptr1+1
:       cmp #<(_levl+3520)
        bne :+
        lda ptr1+1
        cmp #>(_levl+3520)
:       rts
nextrecord:
        clc
        lda ptr2
        adc #3
        sta ptr2
        bcc :+
        inc ptr2+1
:       rts
length:
        sec
        lda ptr2
        sbc ptr3
        pha
        lda ptr2+1
        sbc ptr3+1
        tax
        pla
        rts
invalid:
        lda #0
        tax
        rts
_packmap:
        jsr startmap
@run:   lda (ptr1)
        sta tmp1
        lda (ptr1),y
        sta tmp2
        ldx #0
@more:  inx
        jsr nexttile
        beq @end
        cpx #255
        beq @emit
        lda (ptr1)
        cmp tmp1
        bne @emit
        lda (ptr1),y
        cmp tmp2
        beq @more
@emit:  jsr emit
        jsr length
        cpx #6          ; 1536 bytes, fall back to raw before another run
        bcs invalid
        bra @run
@end:   jsr emit
        jmp length
emit:   txa
        sta (ptr2)
        lda tmp1
        sta (ptr2),y
        iny
        lda tmp2
        sta (ptr2),y
        dey
        bra nextrecord

_unpackmap:
        jsr startmap
@run:   lda (ptr2)      ; caller appends a zero sentinel
        beq invalid
        tax
        lda (ptr2),y
        sta tmp1
        iny
        lda (ptr2),y
        sta tmp2
        dey
        jsr nextrecord
@more:  lda tmp1
        sta (ptr1)
        lda tmp2
        sta (ptr1),y
        jsr nexttile
        beq @end
        dex
        bne @more
        bra @run
@end:   cpx #1
        bne invalid
        jmp length
