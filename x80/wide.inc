; Native 32-bit arithmetic. A:X:$32:$33 holds the left operand, low
; byte first. Stacked right operand starts at SP+3. All branches relative.
.ifdef FN_w1
        sta $28
        stx $29
        ldy #3
        lda ($28),y
        sta $33
        dey
        lda ($28),y
        sta $32
        dey
        lda ($28),y
        tax
        lda ($28)
        rts
.endif
.ifdef FN_w2
        sta $34
        stx $35
        tsx
        lda $103,x
        sta $28
        lda $104,x
        sta $29
        ldy #3
        lda $33
        sta ($28),y
        dey
        lda $32
        sta ($28),y
        dey
        lda $35
        sta ($28),y
        tax
        lda $34
        sta ($28)
        rts
.endif
.ifdef FN_w3
        stx $35
        tsx
        ldy $103,x
        sty $32
        ldy $104,x
        sty $33
        ldx $35
        rts
.endif
.if .defined(FN_w4) .or .defined(FN_w5)
        ldy #0
.ifdef FN_w4
        cpx #128
        bcc :+
        dey
:
.endif
        sty $32
        sty $33
        rts
.endif
.ifdef FN_w7
        pha
        lda $33
        eor #128
        sta $33
        pla
        rts
.endif
.macro negword addr
        sec
        .repeat 4,I
        lda #0
        sbc addr+I
        sta addr+I
        .endrepeat
.endmacro
.macro retword addr
        lda addr+3
        sta $33
        lda addr+2
        sta $32
        ldx addr+1
        lda addr
        rts
.endmacro
.if .defined(FN_w0) .or .defined(FN_w6) .or .defined(WBINARY)
        sta $34
        stx $35
        lda $32
        sta $36
        lda $33
        sta $37
.endif
.ifdef FN_w0
        negword $34
        retword $34
.endif
.ifdef WBINARY
        tsx
        .repeat 4,I
        lda $103+I,x
        sta $38+I
        .endrepeat
.endif
.if .defined(FN_w8) .or .defined(FN_w9)
.ifdef FN_w8
        clc
.else
        sec
.endif
        .repeat 4,I
        lda $34+I
.ifdef FN_w8
        adc $38+I
.else
        sbc $38+I
.endif
        sta $34+I
        .endrepeat
        retword $34
.endif
.ifdef FN_w10
        .repeat 4,I
        stz $3c+I
        .endrepeat
        ldy #32
mul:    lsr $3b
        ror $3a
        ror $39
        ror $38
        bcc next
        clc
        .repeat 4,I
        lda $3c+I
        adc $34+I
        sta $3c+I
        .endrepeat
next:   asl $34
        rol $35
        rol $36
        rol $37
        dey
        bne mul
        retword $3c
.endif
.if .defined(FN_w15) .or .defined(FN_w16)
.ifdef FN_w15
        lda $37
        eor #128
        sta $37
        lda $3b
        eor #128
        sta $3b
.endif
        ldy #3
scan:   lda $34,y
        cmp $38,y
        bne diff
        dey
        bpl scan
        lda #0
        tax
        rts
diff:   bcc less
        lda #1
        ldx #0
        rts
less:   lda #255
        tax
        rts
.endif
.if .defined(FN_w11) .or .defined(FN_w12) .or .defined(FN_w13) .or .defined(FN_w14)
.if .defined(FN_w11) .or .defined(FN_w12)
        lda $37
        sta $44
        bpl :+
        negword $34
:       lda $3b
        bpl :+
.ifdef FN_w11
        eor $44
        sta $44
.endif
        negword $38
:
.endif
        .repeat 4,I
        stz $3c+I
        .endrepeat
        ldy #32
div:    asl $34
        .repeat 3,I
        rol $35+I
        .endrepeat
        .repeat 4,I
        rol $3c+I
        .endrepeat
        sec
        .repeat 4,I
        lda $3c+I
        sbc $38+I
        sta $40+I
        .endrepeat
        bcc :+
        inc $34
        .repeat 4,I
        lda $40+I
        sta $3c+I
        .endrepeat
:       dey
        bne div
.if .defined(FN_w11) .or .defined(FN_w13)
answer = $34
.else
answer = $3c
.endif
.if .defined(FN_w11) .or .defined(FN_w12)
        bit $44
        bpl :+
        negword answer
:
.endif
        retword answer
.endif
