; SHA-256 compression, little-endian lanes. The lookup tables implement
; the three rotations of each sigma by linearity over XOR.
.setcpu "65C02"
.export _sha_compress, _sha_state, _sha_block, _sha_clear
.import _sha_k

.segment "BSS"
_sha_block: .res 64
_sha_state: .res 32
schedule:   .res 256
work:       .res 32
aa=work
bb=aa+4
cc=bb+4
dd=cc+4
ee=dd+4
ff=ee+4
gg=ff+4
hh=gg+4
sum: .res 4
mix: .res 4
src: .res 4

.segment "RODATA"
; For each output byte combine the corresponding input byte and its
; three neighbours. The small sigmas omit wrap bits on logical shifts.
.macro table name, expr
name:
    .repeat 256,v
        .byte <(expr)
    .endrepeat
.endmacro
table a0, v>>2
table a1, (v<<6) ^ (v>>5)
table a2, (v<<3) ^ (v>>6)
table a3, v<<2
table e0, (v>>6) ^ (v<<7)
table e1, (v<<2) ^ (v>>3)
table e2, v<<5
table e3, v>>1
table s0, (v>>7) ^ (v>>3)
table s1, (v<<1) ^ (v<<5)
table s3, v<<6
table s4, v<<1
table t2, (v<<6) ^ (v>>1) ^ (v>>3)
table t3, (v<<7) ^ (v<<5)
table t4, (v>>1) ^ (v>>3)

.segment "CODE"
.macro add dest, operand
    clc
    .repeat 4,i
        lda dest+i
        adc operand+i
        sta dest+i
    .endrepeat
.endmacro
.macro indexed operand
    clc
    .repeat 4,i
        lda sum+i
        adc operand+i,x
        sta sum+i
    .endrepeat
.endmacro
.macro bigsigma input, t0,t1,ta,tb
    .repeat 4,i
        ldy input+i
        lda t0,y
        ldy input+((i+1) .mod 4)
        eor t1,y
        ldy input+((i+2) .mod 4)
        eor ta,y
        ldy input+((i+3) .mod 4)
        eor tb,y
        sta mix+i
    .endrepeat
.endmacro
_sha_compress:
    .repeat 32,i
        lda _sha_state+i
        sta work+i
    .endrepeat
    ldx #0
decode:
    .repeat 4,i
        lda _sha_block+3-i,x
        sta schedule+i,x
    .endrepeat
    txa
    clc
    adc #4
    tax
    cmp #64
    bne decode
expand:
    .repeat 4,i
        ldy schedule-60+i,x
        lda s0,y
        ldy schedule-60+((i+1) .mod 4),x
        .if i=3
            eor s4,y
        .else
            eor s1,y
        .endif
        ldy schedule-60+((i+2) .mod 4),x
        eor a0,y
        ldy schedule-60+((i+3) .mod 4),x
        eor s3,y
        sta sum+i
    .endrepeat
    clc
    .repeat 4,i
        ldy schedule-8+((i+2) .mod 4),x
        .if i<2
            lda t2,y
        .else
            lda t4,y
        .endif
        ldy schedule-8+((i+3) .mod 4),x
        eor t3,y
        .if i<3
            ldy schedule-8+i+1,x
            eor a0,y
        .endif
        adc sum+i
        sta sum+i
    .endrepeat
    indexed schedule-64
    clc
    .repeat 4,i
        lda sum+i
        adc schedule-28+i,x
        sta schedule+i,x
    .endrepeat
    txa
    clc
    adc #4
    tax
    beq round
    jmp expand
round:
    bigsigma ee,e0,e1,e2,e3
    clc
    .repeat 4,i
        lda ff+i
        eor gg+i
        and ee+i
        eor gg+i
        adc mix+i
        sta sum+i
    .endrepeat
    add sum,hh
    indexed _sha_k
    indexed schedule
    bigsigma aa,a0,a1,a2,a3
    clc
    .repeat 4,i
        lda aa+i
        eor bb+i
        and cc+i
        sta src+i
        lda aa+i
        and bb+i
        ora src+i
        adc mix+i
        sta mix+i
    .endrepeat
    ; Advance the working state without a per-byte loop.
    .repeat 12,i
        lda gg+3-i
        sta hh+3-i
    .endrepeat
    clc
    .repeat 4,i
        lda dd+i
        adc sum+i
        sta ee+i
    .endrepeat
    .repeat 12,i
        lda cc+3-i
        sta dd+3-i
    .endrepeat
    clc
    .repeat 4,i
        lda sum+i
        adc mix+i
        sta aa+i
    .endrepeat
    txa
    clc
    adc #4
    tax
    beq finish
    jmp round
finish:
    .repeat 8,i
        add _sha_state+i*4,work+i*4
    .endrepeat
    rts
_sha_clear:
    ldx #0
wipe:
    stz schedule,x
    inx
    bne wipe
    ldx #95
:   stz _sha_block,x
    dex
    bpl :-
    ldx #43
:   stz work,x
    dex
    bpl :-
    rts
