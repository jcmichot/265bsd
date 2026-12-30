; General V7 indirect walk. Keep the low offset in A for a leaf hit.
; At depth one, the parent index consists of bits 7..13. At depth
; two it consists of bits 14..15. $3f55 applies the final mask.
.setcpu "65C02"
.org $3f39
        lda $663d
        ldx $6642
        beq $3f55
        asl
        lda $663e
        dex
        bne triple
        rol
        bra $3f55
triple: .repeat 6
        lsr
        .endrepeat
        bra $3f55
