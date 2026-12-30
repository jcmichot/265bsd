; Overlay 2. Caller already excluded reserved slots and checked scan mask.
; Saved slot at argument offset 5. Return through original cc65 epilogue.
.setcpu "65C02"
.org $8bb3
        stz $68df ; board type, outside saved ZP and per-drive tags
        ldy #5
        lda ($80),y
        asl
        asl
        asl
        asl
        tax
        lda $c08f,x
        cmp #$33
        bne crystal
        stz $c08f,x
        lda $c08e,x
        pha
        lda #3
        sta $c08e,x
        lda $c08b,x
        cmp #$33
        bne restore
        lda $c08a,x
        and #$f0
        cmp #$40
        bne restore
        pla
        sta $c08e,x
        inc $68df
        ldy #6
:       lda label,y
        sta $8600,y
        dey
        bpl :-
        bra yes
restore:pla
        sta $c08e,x
crystal:
        lda $c08a,x
        pha
        lda $c08b,x
        pha
        stz $c08a,x
        stz $c08b,x
        ldy #0
        lda $c08c,x
        cmp #14
        bne done
        lda $c08d,x
        cmp #99
        bne done
        lda #2
        sta $c08a,x
        lda $c08c,x
        bne done
        lda $c08d,x
        and #$e0
        bne done
        iny
done:   pla
        sta $c08b,x
        pla
        sta $c08a,x
        tya
        bra out
yes:    lda #1
out:    ldx #0
        jmp $8cb2
label:  .byte "LANceGS"
