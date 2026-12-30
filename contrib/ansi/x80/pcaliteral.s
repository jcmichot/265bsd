; Determine whether a scanned integer spelling needs a 32-bit type.
; cc65 fastcall: A=explicit unsigned suffix, stack: byte length, pointer.
; Lexer has already checked the spelling; no source or target word is
; modified. Return an unsigned byte and release the three stack bytes.
.setcpu "65C02"
.importzp sp, ptr1, tmp1
.import incsp3
.export _pcaliteral
.segment "CODE"
.proc _pcaliteral
    sta tmp1
    ldy #1
    lda (sp),y
    sta ptr1
    iny
    lda (sp),y
    sta ptr1+1
    lda (sp)            ; spelling length
    tax
    ldy #0
    lda (ptr1)
    cmp #'0'
    beq based
    cpx #5
    bcc narrow
    bne wide
    ldx #0
    lda tmp1
    beq dec_loop
    ldx #5
dec_loop:
    lda (ptr1),y
    cmp limits,x
    bne compare
    inx
    iny
    cpy #5
    bne dec_loop
    bra narrow
compare:
    bcs wide
    bra narrow
based:
    stz tmp1
    iny
    lda (ptr1),y
    ora #32
    cmp #'x'
    bne octal
    inc tmp1
    dex
    iny
octal:
    dex
zeros:
    cpx #0
    beq narrow
    lda (ptr1),y
    cmp #'0'
    bne digits
    iny
    dex
    bra zeros
digits:
    lda tmp1
    beq oct_size
    cpx #5
    bcs wide
    bra narrow
oct_size:
    cpx #6
    bcc narrow
    bne wide
    lda (ptr1),y
    cmp #'2'
    bcs wide
narrow:
    lda #0
    bra finish
wide:
    lda #1
finish:
    ldx #0
    jmp incsp3
.endproc
.segment "RODATA"
limits: .byte "3276765535"
