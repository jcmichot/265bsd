.include "symbols.inc"
.org $8000
        lda request
        cmp #115
        beq :+
        lda #1
        rts
:       stz request
        sei
        lda choice
        sta current
        lda #<restore
        ldx #>restore
        jsr fetch
        beq :+
        cli
        rts
:       jmp $6900
