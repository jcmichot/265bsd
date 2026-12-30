; Native finite binary64. The result occupies A, X, $32..$37.
; Scratch numbers carry a 53-bit significand and a biased 11-bit
; exponent. All internal control flow must remain PC-relative.
DLeft = $30
DRight = $3a
DTemp = $44
.macro dreturn
        ldx $31
        lda $30
        rts
.endmacro
.macro dzero
        .local clearloop
        ldy #7
clearloop: lda #0
        sta $30,y
        dey
        bpl clearloop
        dreturn
.endmacro
.macro dshift base,dir
        .ifblank dir
        asl base
        .repeat 6,j
        rol base+1+j
        .endrepeat
        .else
        lsr base+6
        .repeat 6,j
        ror base+5-j
        .endrepeat
        .endif
.endmacro
.macro dinc base
        inc base+7
        bne :+
        inc base+8
:
.endmacro
.macro ddec base
        lda base+7
        bne :+
        dec base+8
:       dec base+7
.endmacro
.macro dunpack base
        lda base+7
        and #$80
        sta base+9
        lda base+7
        and #$7f
        sta base+8
        lda base+6
        .repeat 4
        lsr base+8
        ror
        .endrepeat
        sta base+7
        ora base+8
        beq :+
        lda base+6
        and #15
        ora #16
        sta base+6
:
.endmacro
.macro dpack
        lda $38
        cmp #8
        bcs :+
        ora $37
        bne :++
:       dzero
:       lda $36
        and #15
        sta $36
        lda $37
        .repeat 4
        asl
        rol $38
        .endrepeat
        ora $36
        sta $36
        lda $38
        ora $39
        sta $37
        dreturn
.endmacro
.ifdef FN_w24
        sta $28
        stx $29
        ldy #7
:       lda ($28),y
        sta $30,y
        dey
        bpl :-
        lda ($28)
        ldx $31
        rts
.endif
.ifdef FN_w25
        sta $30
        stx $31
        tsx
        lda $103,x
        sta $28
        lda $104,x
        sta $29
        ldy #7
:       lda $30,y
        sta ($28),y
        dey
        bpl :-
        dreturn
.endif
.ifdef FN_w26
        sta $30
        stx $31
        tsx
        .repeat 4,j
        lda $103+j,x
        sta $34+j
        .endrepeat
        dreturn
.endif
.ifdef FN_w27
        pha
        lda $37
        eor #128
        sta $37
        pla
        rts
.endif
.if .defined(FN_w28) .or .defined(FN_w37)
        sta $30
        stx $31
        stz $39
.ifdef FN_w28
        lda $33
        bpl :+
        lda #128
        sta $39
        sec
        .repeat 4,j
        lda #0
        sbc $30+j
        sta $30+j
        .endrepeat
:
.endif
        lda $30
        ora $31
        ora $32
        ora $33
        bne :+
        dzero
:       stz $34
        stz $35
        stz $36
        lda #<1075
        sta $37
        lda #>1075
        sta $38
inormal: dshift DLeft
        ddec DLeft
        lda $36
        and #16
        beq inormal
        dpack
.endif
.ifdef FN_w29
        sta $30
        stx $31
        dunpack DLeft
        lda $38
        cmp #4
        beq :+
        cmp #3
        bne underint
        lda $37
        cmp #255
        beq intshift
underint:
        dzero
:       lda $37
        cmp #31
        bcc intshift
        dzero
intshift:
        dshift DLeft,right
        inc $37
        lda $37
        cmp #51
        bne intshift
        bit $39
        bpl :+
        sec
        .repeat 4,j
        lda #0
        sbc $30+j
        sta $30+j
        .endrepeat
:       dreturn
.endif
; Expand a finite binary32 value into binary64 by shifting the fraction
; 29 places and rebiasing its exponent. The inverse truncates.
.ifdef FN_w35
        sta $30
        stx $31
        lda $33
        and #128
        sta $39
        lda $32
        asl
        lda $33
        rol
        bne :+
        dzero
:       clc
        adc #128
        sta $37
        lda #3
        adc #0
        sta $38
        lda $32
        ora #128
        sta $32
        stz $33
        stz $34
        stz $35
        stz $36
        ldx #29
:       dshift DLeft
        dex
        bne :-
        dpack
.endif
.ifdef FN_w36
        sta $30
        stx $31
        dunpack DLeft
        sec
        lda $37
        sbc #128
        sta $37
        lda $38
        sbc #3
        beq :+
        dzero
:       ldx #29
:       dshift DLeft,right
        dex
        bne :-
        lda $37
        lsr
        ora $39
        sta $33
        lda $32
        and #127
        bcc :+
        ora #128
:       sta $32
        dreturn
.endif
.if .defined(FN_w30) .or .defined(FN_w31) .or .defined(FN_w32) .or .defined(FN_w33) .or .defined(FN_w34)
        sta $30
        stx $31
        tsx
        ldy #0
:       lda $103,x
        sta DRight,y
        inx
        iny
        cpy #8
        bne :-
.ifdef FN_w31
        lda DRight+7
        eor #128
        sta DRight+7
.endif
        ; Canonicalise both signed zeros before magnitude comparison.
        .repeat 2,j
        lda DLeft+10*j+7
        and #127
        ora DLeft+10*j+6
        bne :+
        stz DLeft+10*j+7
:
        .endrepeat
.ifdef FN_w34
        lda $37
        eor DRight+7
        bmi signonly
        ldx #7
:       lda DLeft,x
        cmp DRight,x
        bne different
        dex
        bpl :-
        lda #0
        tax
        rts
different:
        bcs signonly
        lda $37
        eor #128
        bra verdict
signonly:
        lda $37
verdict:
        bmi smaller
        lda #1
        ldx #0
        rts
smaller:
        lda #255
        tax
        rts
.else
        dunpack DLeft
        dunpack DRight
.if .defined(FN_w30) .or .defined(FN_w31)
        ; Put the operand with the greater magnitude first.
        ldx #8
compare:
        lda DLeft,x
        cmp DRight,x
        bne ordered
        dex
        bpl compare
        bra aligned
ordered:
        bcs alignexp
        ldx #9
swapnum:
        lda DLeft,x
        ldy DRight,x
        sty DLeft,x
        sta DRight,x
        dex
        bpl swapnum
alignexp:
        sec
        lda DLeft+7
        sbc DRight+7
        tax
        lda DLeft+8
        sbc DRight+8
        bne tiny
        cpx #54
        bcs tiny
        cpx #0
        beq aligned
alignloop:
        dshift DRight,right
        dex
        bne alignloop
        bra aligned
tiny:   dpack
aligned:
        lda DLeft+9
        eor DRight+9
        bmi subtract
        clc
        ldx #249
addloop: lda DLeft-249+256,x
        adc DRight-249+256,x
        sta DLeft-249+256,x
        inx
        bne addloop
        lda $36
        and #32
        beq sumdone
        dshift DLeft,right
        dinc DLeft
sumdone:
        dpack
subtract:
        sec
        .repeat 7,j
        lda DLeft+j
        sbc DRight+j
        sta DLeft+j
        .endrepeat
        ldx #53
normdiff:
        lda $36
        and #16
        bne diffdone
        dshift DLeft
        ddec DLeft
        dex
        bne normdiff
        dzero
diffdone:
        dpack
.else
        lda $37
        ora $38
        beq nulloperand
        lda DRight+7
        ora DRight+8
        bne nonzero
nulloperand:
        dzero
nonzero:
        lda $39
        eor DRight+9
        sta $39
        ldx #6
:       stz DTemp,x
        dex
        bpl :-
.ifdef FN_w32
        clc
        lda $37
        adc DRight+7
        sta $37
        lda $38
        adc DRight+8
        sta $38
        sec
        lda $37
        sbc #255
        sta $37
        lda $38
        sbc #3
        sta $38
        ldx #53
product:
        lda DRight
        lsr
        bcc skipadd
        clc
        .repeat 7,j
        lda DTemp+j
        adc DLeft+j
        sta DTemp+j
        .endrepeat
skipadd:
        dex
        beq productdone
        dshift DTemp,right
        dshift DRight,right
        bra product
productdone:
        lda DTemp+6
        and #32
        beq copyresult
        dshift DTemp,right
        dinc DLeft
.else
        sec
        lda $37
        sbc DRight+7
        sta $37
        lda $38
        sbc DRight+8
        sta $38
        clc
        lda $37
        adc #255
        sta $37
        lda $38
        adc #3
        sta $38
        ldx #53
quotient:
        dshift DTemp
        ldy #6
comparediv:
        lda DLeft,y
        cmp DRight,y
        bne divtest
        dey
        bpl comparediv
divtest:
        bcc nextbit
        sec
        .repeat 7,j
        lda DLeft+j
        sbc DRight+j
        sta DLeft+j
        .endrepeat
        inc DTemp
nextbit:
        dshift DLeft
        dex
        bne quotient
        lda DTemp+6
        and #16
        bne copyresult
        ddec DLeft
        ldx #1
        bra quotient
.endif
copyresult:
        ldx #6
:       lda DTemp,x
        sta DLeft,x
        dex
        bpl :-
        dpack
.endif
.endif
.endif
