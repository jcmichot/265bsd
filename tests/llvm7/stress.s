; Même processus durant 2048 tours. Vérifier A, X, Y, C et SP.
.setcpu "65C02"
.segment "CODE"
.macro sys n
    sec
    brk
    .byte n
    bcs :+
    brk
    .byte 1
:
.endmacro
    tsx
    stx initial
    sys 20
    sta savedPid
    sys 64
    sta limit
    sys 66
    sta parent
    lda #255
    sta $9f04
    ldy #8
outer:
    ldx #0
loop:
    stx expectedX
    sty expectedY
    sys 20
    cmp savedPid
    bne fail
    sys 24
    cmp #0
    bne fail
    sys 64
    cmp limit
    bne fail
    sys 47
    cmp #0
    bne fail
    sys 66
    cmp parent
    bne fail
    lda #255
    sta $9f04
    sys 6
    cmp #255
    bne fail
    cpx expectedX
    bne fail
    cpy expectedY
    bne fail
    tsx
    cpx initial
    bne fail
    ldx expectedX
    inx
    bne loop
    dey
    bne outer
    ldx #0
print:
    lda message,x
    beq fail
    phx
    jsr $0300
    plx
    inx
    bra print
fail:
    brk
    .byte 1
initial: .byte 0
expectedX: .byte 0
expectedY: .byte 0
savedPid: .byte 0
limit: .byte 0
message: .asciiz "FASTPASS"
parent: .byte 0
