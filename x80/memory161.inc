; PCC leaves $9800..$9cff free between the image and process arguments.
; Allocation map at $9800: zero=free, $ff=continuation, 1..75=run length.
; The first payload block is $9850. The kernel clears this area at exec.
.ifdef FN_malloc
        clc
        adc #15
        sta $28
        txa
        adc #0
        bcs fail
        cmp #5
        bcs fail
        ldy #4
round:  lsr
        ror $28
        dey
        bne round
        lda $28
        beq fail
        ldx #0
scan:   lda $9800,x
        bne occupied
        iny
        cpy $28
        beq found
        bra advance
occupied:
        ldy #0
advance:inx
        cpx #75
        bcc scan
fail:   lda #0
        tax
        rts
found:  lda #255
mark:   dey
        beq first
        sta $9800,x
        dex
        bra mark
first:  lda $28
        sta $9800,x
        txa
        clc
        adc #5
        sta $28
        lsr
        lsr
        lsr
        lsr
        ora #$98
        tax
        lda $28
        asl
        asl
        asl
        asl
        rts
.endif
.ifdef FN_free
        cpx #$98
        bcc done
        cpx #$9d
        bcs done
        sta $28
        and #15
        bne done
        txa
        and #7
        ldy #4
shift:  asl $28
        rol
        dey
        bne shift
        sec
        sbc #5
        bcc done
        tax
        ldy $9800,x
        beq done
        cpy #255
        beq done
clear:  stz $9800,x
        inx
        dey
        bne clear
done:   rts
.endif
; Save the stack pointer and the return address. Only valid while the
; function containing setjmp is active. No signal mask is saved.
.ifdef FN_setjmp
        sta $28
        stx $29
        tsx
        txa
        sta ($28)
        ldy #1
        lda $101,x
        sta ($28),y
        iny
        lda $102,x
        sta ($28),y
        lda #0
        tax
        rts
.endif
.ifdef FN_longjmp
        sta $28
        stx $29
        tsx
        lda $103,x
        sta $2a
        lda $104,x
        sta $2b
        ora $2a
        bne restore
        inc $2a
restore:lda ($28)
        tax
        txs
        ldy #1
        lda ($28),y
        sta $101,x
        iny
        lda ($28),y
        sta $102,x
        lda $2a
        ldx $2b
        rts
.endif
