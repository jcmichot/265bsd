; Native PCC ABI. Each caller owns a six-byte descriptor containing
; base, current and exclusive limit. No process-global allocation state.
.if .defined(FN_fastinit) .or .defined(FN_fastalloc) .or .defined(FN_fastmark) .or .defined(FN_fastrelease)
        sta $28
        stx $29
        ora $29
        beq invalid
        tsx
.ifdef FN_fastinit
        lda $103,x
        ora $104,x
        beq invalid
        lda $105,x
        ora $106,x
        beq invalid
        clc
        lda $103,x
        adc $105,x
        sta $2a
        lda $104,x
        adc $106,x
        bcs invalid
        ldy #5
        sta ($28),y
        dey
        lda $2a
        sta ($28),y
        ldy #0
        lda $103,x
        sta ($28),y
        iny
        lda $104,x
        sta ($28),y
        bra commit
.endif
.ifdef FN_fastmark
        ldy #3
        lda ($28),y
        tax
        dey
        lda ($28),y
        rts
.endif
.ifdef FN_fastalloc
        lda $103,x
        ora $104,x
        beq invalid
        ldy #2
        clc
        lda ($28),y
        sta $2c
        adc $103,x
        sta $2a
        iny
        lda ($28),y
        sta $2d
        adc $104,x
        bcs invalid
        sta $2b
        ldy #4
        lda ($28),y
        cmp $2a
        iny
        lda ($28),y
        sbc $2b
        bcc invalid
        ldy #2
        lda $2a
        sta ($28),y
        iny
        lda $2b
        sta ($28),y
        lda $2c
        ldx $2d
        rts
.endif
.ifdef FN_fastrelease
        ldy #0
        lda $103,x
        cmp ($28),y
        iny
        lda $104,x
        sbc ($28),y
        bcc invalid
        iny
        lda ($28),y
        cmp $103,x
        iny
        lda ($28),y
        sbc $104,x
        bcc invalid
.endif
.if .defined(FN_fastinit) .or .defined(FN_fastrelease)
commit: ldy #2
        lda $103,x
        sta ($28),y
        iny
        lda $104,x
        sta ($28),y
        lda #1
        ldx #0
        rts
.endif
invalid:lda #0
        tax
        rts
.endif
