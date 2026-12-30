; 40 * (256 * 5 + 6) cycles, environ 50 ms a 1,023 MHz.
; Ne pas modifier le VIA ou les registres de la TimeMaster.
.setcpu "65C02"
.export _delay50
.segment "CODE"
_delay50:
        ldy #40
outer:  ldx #0
inner:  dex
        bne inner
        dey
        bne outer
        rts
