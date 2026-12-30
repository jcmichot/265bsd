; The release reserves $4fbc..$505f for the optional name accelerator.
; Local directories use the original V7 search, including its access checks.
.setcpu "65C02"
.segment "CODE"
.org $4fbc
.export part
search: lda $6572
        ldx $6573
        jmp $3215
part:   lda $6639
        beq local
        lda $65c6
        cmp #5
        bcc local
        cmp #7
        bcs local
        bra remote
local:  jmp $50b0
remote: ldy #0
copy:   lda ($88),y
        beq end
        cmp #'/'
        beq end
        sta $6a00,y
        iny
        bne copy
fail:   jmp $519e
end:    lda #0
        sta $6a00,y
        tya
        clc
        adc $88
        sta $6570
        lda $89
        adc #0
        sta $6571
        ; Both overlays use the existing save/restore gate. A zero
        ; return suppresses the data-sector read after the overlay.
        ; Preserve a directory window while stat runs. The mapper
        ; discards this hint if the directory itself has been recycled.
        ldy $e0f0
        lda $68e0,y
        sta $69fd
        stz $69ff
        lda #107
        jsr run
        lda $69ff
        beq fail
        cmp #254
        beq local
        cmp #255
        bne found
        lda #75
        jsr run
        lda $69ff
        cmp #32
        bcs fail
found:
        ldx #0
        jmp $5085
run:    sta $67e6
        ldy $e0f0
        lda #0
        sta $68e0,y
        ldx #8
        jmp $671e
.res $5043-*, $ea
; The last fill invalidates all other file tags on a window change.
; A mismatch here forces that fill, even for an arbitrary seek.
        ldx #1
check:  lda $664c,x
        cmp $68dd,x
        bne miss
        dex
        bpl check
        rts
miss:   ldx $e0f0
        stz $68e0,x
        rts
.assert * <= $5058, error, "component hook overflow"
