; Network file tags identify the open inode. The window is selected by
; the top two bytes of the byte offset, never by a wrapping sector index.
.setcpu "65C02"
.org $417c
        lda $6639
        beq disk
        lda $65c6
        cmp #5
        bcc disk
        ldy #32
        lda $f8fc
        cmp #21
        bcc mapped
        jsr $5043
        ldy #140
mapped: sty $67e6
        ldx $f8fc
        lda $663d
        bra $41b4
disk:   lda #$ee
        sta $663f
        lda #$f8
        sta $6640
        lda $6650
        sta $6641
        jsr $4317
.res $41b4-*, $ea
