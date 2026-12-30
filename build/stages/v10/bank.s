; Copy eight consecutive sectors using the kernel AUX entry.
; Keep the IRQ boundary at 512 bytes and retain bank accounting.
.setcpu "65C02"
.export _readBand
pushax = $5ff8
_readBand:
        sta page
        stx bank
        lda #$ac
        sta dest
loop:   lda #1
        jsr pushax
        lda bank
        jsr pushax
        lda page
        jsr pushax
        lda #0
        ldx dest
        jsr $51e7
        inc page
        inc page
        inc dest
        inc dest
        lda dest
        cmp #$bc
        bne loop
        rts
page: .byte 0
bank: .byte 0
dest: .byte 0
