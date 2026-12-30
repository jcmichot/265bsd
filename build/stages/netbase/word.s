; AX = register address. Return high byte in X, low in A.
; No indexed access to DATA: even dummy reads advance the W5100.
.setcpu "65C02"
word:
        pha
        txa
        jsr $58ab
        pla
        jsr $58b5
        jsr $58b9
        pha
        jsr $58b9
        plx
        rts
