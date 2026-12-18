; Redemarrage a froid par le vecteur RESET de la ROM Apple //e.
; Conserver le programme en RAM principale jusqu'au saut final.
.setcpu "65C02"
.export _coldStart
.segment "CODE"
_coldStart:
        sei
        cld
        lda $0310            ; IRQ TimeMaster active uniquement
        beq :+
        lda #4
        sta $c0c1
        sta $c0c3
:       stz $c000            ; 80STORE off
        stz $c002
        stz $c004
        stz $c008
        stz $c00c
        stz $c073
        lda $03f3
        sta $03f4            ; invalide le controle de reprise a chaud
        bit $c082            ; ROM visible, ecritures LC interdites
        ldx #$ff
        txs
        jmp ($fffc)
