; C89 execution-character decoder for cc65 (fastcall char ** in AX).
; Exit AX: decoded byte in A, X=0; X=1 on invalid/out-of-range escape.
; ptr1 points to the caller's cursor; ptr2 is the work cursor.
.setcpu "65C02"
.importzp ptr1, ptr2, tmp1, tmp2
.export _pcaescape
.segment "CODE"
.proc _pcaescape
    sta ptr1
    stx ptr1+1
    ldy #0
    lda (ptr1),y
    sta ptr2
    iny
    lda (ptr1),y
    sta ptr2+1
    lda (ptr2)
    jsr advance
    cmp #92
    beq :+
    jmp done
:
    lda (ptr2)
    jsr advance
    cmp #'x'
    beq hex
    cmp #'0'
    bcc simple
    cmp #'8'
    bcs simple
    and #7
    sta tmp1
    ldx #2
; First octal digit is already consumed; at most two may follow.
octal:
    lda (ptr2)
    cmp #'0'
    bcc result
    cmp #'8'
    bcs result
    and #7
    sta tmp2
    lda tmp1
    cmp #32
    bcs bad
    asl
    asl
    asl
    ora tmp2
    sta tmp1
    jsr advance
    dex
    bne octal
    bra result
; Unlike octal, hexadecimal escapes continue until a non-hex digit.
; Reject values wider than one target byte before the next shift.
hex:
    stz tmp1
    ldy #0
hexloop:
    lda (ptr2)
    cmp #'0'
    bcc hexend
    cmp #'9'+1
    bcc digit
    ora #32
    cmp #'a'
    bcc hexend
    cmp #'f'+1
    bcs hexend
    sec
    sbc #'a'-10
    bra hexadd
digit:
    and #15
hexadd:
    tax
    lda tmp1
    cmp #16
    bcs bad
    asl
    asl
    asl
    asl
    sta tmp1
    txa
    ora tmp1
    sta tmp1
    ldy #1
    jsr advance
    bra hexloop
hexend:
    cpy #0
    beq bad
result:
    lda tmp1
    bra done
; Table of standard control escapes; other allowed characters quote themselves.
simple:
    ldx #6
map:
    cmp keys,x
    beq mapped
    dex
    bpl map
    cmp #'?'
    beq done
    cmp #92
    beq done
    cmp #39
    beq done
    cmp #34
    bne bad
    bra done
mapped:
    lda values,x
; Commit the updated source cursor only for a valid character.
done:
    pha
    ldy #0
    lda ptr2
    sta (ptr1),y
    iny
    lda ptr2+1
    sta (ptr1),y
    pla
    ldx #0
    rts
bad:
    ldx #1
    rts
advance:
    inc ptr2
    bne :+
    inc ptr2+1
:   rts
.endproc
.segment "RODATA"
keys: .byte "abfnrtv"
values: .byte 7,8,12,10,13,9,11
