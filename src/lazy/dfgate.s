; Invoke the mounted metadata overlay with a distinct operation code.
; The gate saves and restores X80, including this routine and its stack.
.setcpu "65C02"
.export _requestSpace
.segment "CODE"
_requestSpace:
        ldy $e0f0
        lda $68e0,y
        pha
        lda #0
        sta $68e0,y
        stz $6930
        lda $67e6
        pha
        lda #107
        sta $67e6
        lda #1
        ldx #8
        jsr $671e
        pla
        sta $67e6
        pla
        ldy $e0f0
        sta $68e0,y
        stz $6639
        rts
