.setcpu "65C02"
.importzp sp
.import _entry
.export _putfd
.segment "STARTUP"
        stz sp
        lda #$9b
        sta sp+1
        jsr _entry
        sta $9f04
        brk
        .byte 60
_putfd: brk
        .byte 4
        rts
