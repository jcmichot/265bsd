; AX = physical bank (high) and aligned destination page (low).
; The W5100 SMB reader receives exactly 4096 bytes at $AF00.
.export _storeBand
_storeBand:
        sta $73
        clc
        adc #16
        sta $91
        stz $70
        stz $72
        lda #$af
        sta $71
        lda #2
        sta $74
        lda #16
        sta $90
        txa
        pha
        asl
        tax
        clc
        lda $f02b,x
        adc #8
        sta $f02b,x
        bcc :+
        inc $f02c,x
:       pla
        jmp $425d
