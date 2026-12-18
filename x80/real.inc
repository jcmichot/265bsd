; Single precision for finite normal values. A packed number is four
; little-endian bytes. The arithmetic truncates extra significand bits.
.macro zero_real
        lda #0
        tax
        stz $32
        stz $33
        rts
.endmacro
.macro unpack addr
        lda addr+2
        asl
        rol addr+3
        lda addr+2
        ora #128
        sta addr+2
.endmacro
.macro pack_real
        lda $37
        beq :+
        cmp #255
        bne :++
:       zero_real
:       lsr
        ora $40
        sta $33
        lda $36
        and #127
        bcc :+
        ora #128
:       sta $32
        ldx $35
        lda $34
        rts
.endmacro
.macro normalize
        lda $34
        ora $35
        ora $36
        bne :+
        zero_real
:       bit $36
        bmi :+
        asl $34
        rol $35
        rol $36
        dec $37
        bne :-
        zero_real
:
.endmacro
.ifdef FN_w6
; Convert a real to a 16-bit integer, truncating towards zero.
        lda $37
        sta $40
        unpack $34
        lda $37
        cmp #127
        bcs :+
        zero_real
:       cmp #151
        bcc :+
        zero_real
:       cmp #150
        beq done
        lsr $36
        ror $35
        ror $34
        ina
        bra :-
done:   lda $34
        ldx $35
        bit $40
        bpl :+
        negate
:       rts
.endif
.if .defined(FN_w21) .or .defined(FN_w22)
        stz $40
.ifdef FN_w21
        cpx #128
        bcc :+
        ldy #128
        sty $40
        negate
:
.endif
        sta $34
        stx $35
        stz $36
        lda #150
        sta $37
        normalize
        pack_real
.endif
.if .defined(FN_w17) .or .defined(FN_w18)
.ifdef FN_w18
        lda $3b
        eor #128
        sta $3b
.endif
; Sort magnitudes by exponent, then shift the smaller significand.
        lda $37
        and #127
        sta $40
        lda $3b
        and #127
        cmp $40
        bcc ordered
        ldx #3
swap:   lda $34,x
        ldy $38,x
        sta $38,x
        tya
        sta $34,x
        dex
        bpl swap
ordered:
        lda $37
        and #128
        sta $40
        eor $3b
        sta $41
        unpack $38
        lda $3b
        bne :+
        retword $34
:
        unpack $34
        lda $37
        sec
        sbc $3b
        tax
        beq aligned
shift:  lsr $3a
        ror $39
        ror $38
        dex
        bne shift
aligned:bit $41
        bmi subtract
        clc
        .repeat 3,I
        lda $34+I
        adc $38+I
        sta $34+I
        .endrepeat
        bcc ready
        ror $36
        ror $35
        ror $34
        inc $37
        bra ready
subtract:
        sec
        .repeat 3,I
        lda $34+I
        sbc $38+I
        sta $34+I
        .endrepeat
        bcs positive
        lda $40
        eor #128
        sta $40
        sec
        .repeat 3,I
        lda #0
        sbc $34+I
        sta $34+I
        .endrepeat
positive:
        normalize
ready:
        pack_real
.endif
.if .defined(FN_w19) .or .defined(FN_w20)
        lda $37
        eor $3b
        and #128
        sta $40
        unpack $34
        unpack $38
        lda $37
        beq under
        ldx $3b
        bne :+
under:
        zero_real
:       stz $3c
        stz $3d
        stz $3e
.ifdef FN_w19
; Multiply two 24-bit significands. The 48-bit product occupies
; $38..$3a (low) and $3c..$3e (high).
        clc
        adc $3b
        bcs high
        cmp #127
        bcc under
        bra exp
high:   cmp #127
        bcs under
exp:    sec
        sbc #127
        sta $37
        ldx #24
mul:    lda $38
        lsr
        bcc rotate
        clc
        .repeat 3,I
        lda $3c+I
        adc $34+I
        sta $3c+I
        .endrepeat
rotate: ror $3e
        ror $3d
        ror $3c
        ror $3a
        ror $39
        ror $38
        dex
        bne mul
        bit $3e
        bpl adjust
        inc $37
        bra fpresult
adjust: asl $3a
        rol $3c
        rol $3d
        rol $3e
.else
; Restoring division with one extra remainder bit.
        sec
        sbc $3b
        bcs pos
        cmp #130
        bcc under
        bra exp
pos:    cmp #128
        bcs under
exp:    clc
        adc #127
        sta $37
        ldx #24
        stz $41
div:    sec
        .repeat 3,I
        lda $34+I
        sbc $38+I
        sta $42+I
        .endrepeat
        bcs keep
        lda $41
        bne keep
        cpx #24
        bne skip
        dec $37
        inx
skip:   clc
        bra bitout
keep:
        .repeat 3,I
        lda $42+I
        sta $34+I
        .endrepeat
        sec
bitout: rol $3c
        rol $3d
        rol $3e
        stz $41
        asl $34
        rol $35
        rol $36
        rol $41
        dex
        bne div
.endif
fpresult:
        .repeat 3,I
        lda $3c+I
        sta $34+I
        .endrepeat
        pack_real
.endif
; Compare finite floats by transforming the sign/magnitude encoding
; into unsigned order. Both encodings of zero compare equal.
.ifdef FN_w23
        ldx #4
order:  lda $34,x
        ora $35,x
        ora $36,x
        bne :+
        lda $37,x
        and #127
        sta $37,x
:       lda $37,x
        bmi negative
        ora #128
        sta $37,x
        bra sorted
negative:
        .repeat 4,I
        lda $34+I,x
        eor #255
        sta $34+I,x
        .endrepeat
sorted: cpx #0
        beq compare
        ldx #0
        bra order
compare:ldx #3
scan:   lda $34,x
        cmp $38,x
        bne diff
        dex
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
