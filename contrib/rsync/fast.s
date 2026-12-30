.setcpu "65C02"
.importzp ptr1,ptr2
.import _state4,_words4,_rs_io,_dest
.export _compress4,_burst
.bss
work: .res 16
aa=work
bb=work+4
cc=work+8
dd=work+12
tmp: .res 4
.rodata
order:
.byte 0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15
.byte 0,4,8,12,1,5,9,13,2,6,10,14,3,7,11,15
.byte 0,8,4,12,2,10,6,14,1,9,5,13,3,11,7,15
rot:
.repeat 4
.byte 3,7,11,19
.endrepeat
.repeat 4
.byte 3,5,9,13
.endrepeat
.repeat 4
.byte 3,9,11,15
.endrepeat
.code
; W5100 indirect port with automatic increment. A=0 denotes 256 bytes.
_burst:
    tax
    clc
    lda _rs_io
    adc #7
    sta ptr1
    lda _rs_io+1
    adc #0
    sta ptr1+1
    lda _dest
    sta ptr2
    lda _dest+1
    sta ptr2+1
    ldy #0
copy:
    lda (ptr1)
    sta (ptr2),y
    iny
    dex
    bne copy
    rts

; MD4 compression. All values use little-endian byte order.
.macro addconstant value
    clc
    .repeat 4,i
        lda tmp+i
        adc #((value >> (8*i)) & $ff)
        sta tmp+i
    .endrepeat
.endmacro
_compress4:
    ldx #15
init:
    lda _state4,x
    sta work,x
    dex
    bpl init
    inx
round:
    cpx #16
    bcs second
    ; F = D xor (B and (C xor D))
    .repeat 4,i
        lda cc+i
        eor dd+i
        and bb+i
        eor dd+i
        sta tmp+i
    .endrepeat
    jmp sum
second:
    cpx #32
    bcc :+
    jmp third
:
    ; G = (B and C) or (D and (B xor C))
    .repeat 4,i
        lda bb+i
        and cc+i
        sta tmp+i
        lda bb+i
        eor cc+i
        and dd+i
        ora tmp+i
        sta tmp+i
    .endrepeat
    addconstant $5a827999
    jmp sum
third:
    .repeat 4,i
        lda bb+i
        eor cc+i
        eor dd+i
        sta tmp+i
    .endrepeat
    addconstant $6ed9eba1
sum:
    lda order,x
    asl
    asl
    tay
    clc
    .repeat 4,i
        lda tmp+i
        adc _words4+i,y
        sta tmp+i
    .endrepeat
    clc
    .repeat 4,i
        lda tmp+i
        adc aa+i
        sta tmp+i
    .endrepeat
    ldy rot,x
rotate:
    lda tmp+3
    asl
    rol tmp
    rol tmp+1
    rol tmp+2
    rol tmp+3
    dey
    bne rotate
    .repeat 4,i
        lda dd+i
        sta aa+i
        lda cc+i
        sta dd+i
        lda bb+i
        sta cc+i
        lda tmp+i
        sta bb+i
    .endrepeat
    inx
    cpx #48
    beq finish
    jmp round
finish:
    .repeat 4,j
        clc
        .repeat 4,i
            lda work+4*j+i
            adc _state4+4*j+i
            sta _state4+4*j+i
        .endrepeat
    .endrepeat
    rts
