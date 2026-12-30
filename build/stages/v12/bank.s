; Fastcall AX = page, bank. The kernel advances both addresses after
; each sector. Count all eight accesses in the same bank, modulo 65536.
.setcpu "65C02"
.export _readBand
_readBand:
        sta $71
        stz $70
        stz $72
        lda #$ac
        sta $73
        lda #1
        sta $74
        lda #12
        sta $90
        lda #$bc
        sta $91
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
