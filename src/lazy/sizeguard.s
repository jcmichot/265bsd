; Preserve the original V7 ceiling for local files. Network readers
; map the upper half of the byte offset independently of V7 sectors.
.setcpu "65C02"
.org $4036
        lda $6639
        beq local
        lda $65c6
        cmp #5
        bcs ok
local:  jsr $6757
        lda #1
        sbc $f8f7
        bcc $3ff5
ok:     lda #1
        rts
.res $404f-*, $ea
.org $6757
        lda #0
        cmp $f8f8
        lda #$84
        sbc $f8f9
        lda #$fc
        sbc $f8f6
        rts
.res $676a-*, $ea
