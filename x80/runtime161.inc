; Share the implementation, selecting signed or unsigned at assembly time.
.ifdef FN_ult16
FN_lt16 = 1
UNSIGNED_OP = 1
.endif
.ifdef FN_ugt16
FN_gt16 = 1
UNSIGNED_OP = 1
.endif
.ifdef FN_ule16
FN_le16 = 1
UNSIGNED_OP = 1
.endif
.ifdef FN_uge16
FN_ge16 = 1
UNSIGNED_OP = 1
.endif
.ifdef FN_udiv16
FN_div16 = 1
UNSIGNED_OP = 1
.endif
.ifdef FN_umod16
FN_mod16 = 1
UNSIGNED_OP = 1
.endif
.ifdef FN_ushr16
FN_shr16 = 1
UNSIGNED_OP = 1
.endif
; Position-independent helpers. Binary operators use AX and $28:$29.
; A C function receives argument 1 in AX and argument 2 at SP+3.
.macro negate
        eor #255
        clc
        adc #1
        pha
        txa
        eor #255
        adc #0
        tax
        pla
.endmacro
.ifdef FN_inv16
        eor #255
        pha
        txa
        eor #255
        tax
        pla
        rts
.endif
.ifdef FN_not16
        stx $28
        ora $28
        beq yes
        bra no
boolret = 1
.endif
.if .defined(FN_eq16) .or .defined(FN_ne16)
        eor $28
        sta $28
        txa
        eor $29
        ora $28
.ifdef FN_eq16
        beq yes
.else
        bne yes
.endif
        bra no
boolret = 1
.endif
.if .defined(FN_lt16) .or .defined(FN_gt16) .or .defined(FN_le16) .or .defined(FN_ge16)
; For > and <= compare rhs - lhs. Correct the sign on overflow.
.if .defined(FN_gt16) .or .defined(FN_le16)
        sta $2a
        stx $2b
        sec
        lda $28
        sbc $2a
        lda $29
        sbc $2b
.else
        sec
        sbc $28
        txa
        sbc $29
.endif
.ifdef UNSIGNED_OP
.if .defined(FN_ge16) .or .defined(FN_le16)
        bcs yes
.else
        bcc yes
.endif
.else
        bvc sign
        eor #128
sign:
.if .defined(FN_ge16) .or .defined(FN_le16)
        bpl yes
.else
        bmi yes
.endif
.endif
        bra no
boolret = 1
.endif
.ifdef boolret
no:     lda #0
        ldx #0
        rts
yes:    lda #1
        ldx #0
        rts
.endif
.if .defined(FN_shl16) .or .defined(FN_shr16)
        stx $29
        ldy $28
        beq done
loop:
.ifdef FN_shl16
        asl
        rol $29
.else
.ifdef UNSIGNED_OP
        clc
.else
        ldx $29
        cpx #128
.endif
        ror $29
        ror
.endif
        dey
        bne loop
done:   ldx $29
        rts
.endif
.if .defined(FN_div16) .or .defined(FN_mod16)
; Restoring division. $2a quotient, $2c remainder, $2e sign.
.ifdef UNSIGNED_OP
        sta $2a
        stx $2b
        stz $2e
.else
        stx $2e
        cpx #128
        bcc positive
        negate
positive:
        sta $2a
        stx $2b
        lda $28
.ifdef UNSIGNED_OP
        clc
.else
        ldx $29
        cpx #128
.endif
        bcc unsigned
        negate
        sta $28
        stx $29
.ifdef FN_div16
        lda $2e
        eor #128
        sta $2e
.endif
unsigned:
.endif
        stz $2c
        stz $2d
        ldy #16
step:   asl $2a
        rol $2b
        rol $2c
        rol $2d
        sec
        lda $2c
        sbc $28
        tax
        lda $2d
        sbc $29
        bcc next
        stx $2c
        sta $2d
        inc $2a
next:   dey
        bne step
.ifdef FN_div16
        lda $2a
        ldx $2b
.else
        lda $2c
        ldx $2d
.endif
        bit $2e
        bpl done
        negate
done:   rts
.endif
; Read a second pointer before touching the hardware stack.
.macro pairargs
        sta $2c
        stx $2d
        sta $28
        stx $29
        tsx
        lda $103,x
        sta $2a
        lda $104,x
        sta $2b
.endmacro
.if .defined(FN_memcpy) .or .defined(FN_memset) .or .defined(FN_memcmp)
        pairargs
        lda $105,x
        sta $2e
        lda $106,x
        sta $2f
        ldy #0
loop:   lda $2e
        ora $2f
        beq done
.ifdef FN_memset
        lda $2a
.else
        lda ($2a),y
.endif
.ifdef FN_memcmp
        cmp ($28),y
        bne different
.else
        sta ($28),y
.endif
        iny
        bne decn
        inc $29
        inc $2b
decn:   lda $2e
        bne low
        dec $2f
low:    dec $2e
        bra loop
done:
.ifdef FN_memcmp
        lda #0
        tax
        rts
different:
        lda ($28),y
        sec
        sbc ($2a),y
        ldx #0
        bcs ret
        dex
ret:    rts
.else
        lda $2c
        ldx $2d
        rts
.endif
.endif
.if .defined(FN_strchr) .or .defined(FN_index)
        pairargs
        ldy #0
scan:   lda ($28),y
        cmp $2a
        beq found
        cmp #0
        beq missing
        iny
        bne scan
        inc $29
        bra scan
found:  tya
        clc
        adc $28
        ldx $29
        bcc ret
        inx
ret:    rts
missing:tax
        rts
.endif
; Unsigned V7 bit-fields, allocated low bit first within a 16-bit word.
; Y encodes (shift << 4) | (width - 1). Preserve adjacent fields.
.if .defined(FN_bfread) .or .defined(FN_bfwrite)
.ifdef FN_bfread
        sta $28
        stx $29
.else
        sta $30
        stx $31
.endif
        tya
        and #15
        tax
        stz $2a
        stz $2b
mask:   sec
        rol $2a
        rol $2b
        dex
        bpl mask
        tya
        lsr
        lsr
        lsr
        lsr
        tax
        ldy #1
.ifdef FN_bfread
        lda ($28),y
        sta $31
        lda ($28)
        cpx #0
        beq value
shift:  lsr $31
        ror
        dex
        bne shift
value:  and $2a
        pha
        lda $31
        and $2b
        tax
        pla
        rts
.else
        lda $30
        and $2a
        pha
        sta $30
        lda $31
        and $2b
        pha
        sta $31
        cpx #0
        beq store
shift:  asl $30
        rol $31
        asl $2a
        rol $2b
        dex
        bne shift
store:  lda $2a
        eor #255
        and ($28)
        ora $30
        sta ($28)
        lda $2b
        eor #255
        and ($28),y
        ora $31
        sta ($28),y
        plx
        pla
        rts
.endif
.endif
