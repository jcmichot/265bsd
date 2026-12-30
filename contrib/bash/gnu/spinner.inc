; Foreground Apple80 loader. Main RAM holds odd columns, including 79.
; Keep the underlying cell until a console write replaces the glyph.
; The keyboard latch belongs to the scheduler. Never consume a key here.
activity:
        lda stopped
        bne doneSpin
        lda $c000
        cmp #$83
        beq stopSpin
        lda $9af2
        cmp #60
        beq stopSpin
        cmp #3
        bne :+
        lda $9f04
        beq stopSpin
:       lda $9af2
        cmp #81
        bne doneSpin
        lda $0427
        cmp shown
        beq :+
        sta under
:       inc frame
        lda frame
        and #3
        tax
        lda glyphs,x
        sta shown
        sta $0427
doneSpin:
        lda $9af2
        rts
stopSpin:
        inc stopped
        lda $0427
        cmp shown
        bne doneSpin
        lda under
        sta $0427
        bra doneSpin
glyphs: .byte $fc,$af,$ad,$dc
frame:  .byte 0
shown:  .byte 0
under:  .byte $a0
stopped:.byte 0
