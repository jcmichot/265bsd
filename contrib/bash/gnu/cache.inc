; A previous lease may have been overwritten. Never retain the directory.
; locate selected a physical bank in X and a page address in $72.
.include "cache-addresses.inc"
.res $670-(*-launchStart),0
        lda $9f05
        cmp #>DIRECT
        bcc probe
        bne miss
        lda $9f04
        cmp #<DIRECT
        bcs miss
probe:  phx
        jsr $9af4
        plx
        bcc miss
        lda $8a00,x
        sta ($76)
        lda #0
        jmp resume
miss:   stz $c073
        jmp disk_read

; This position-independent routine executes at $0200 with MAIN zero page
; and stack. $76 is the directory address, i.e. $8800 plus page number.
.res $700-(*-launchStart),0
checkStart:
        lda $73
        clc
        adc #7
        sta $73
        ldy #240
        ldx #0
compareTag:
        lda ($72),y
        cmp $0200+(stamp-checkStart),x
        beq :+
        clc
        rts
:
        iny
        inx
        cpx #10
        bne compareTag
        lda ($72),y
        cmp $76
        bne invalid
        iny
        lda ($72),y
        cmp $77
        bne invalid
        lda $73
        sec
        sbc #7
        sta $73
        stz $70
        stz $71
        stz $74
        stz $75
        ldx #8
        ldy #0
        stz $78
nextGroup:
        .repeat 4,i
        lda ($72),y
        clc
        adc $70+i+(i>=2)*2
        asl
        adc #0
        sta $70+i+(i>=2)*2
        iny
        .endrepeat
        cpy $78
        bne nextGroup
        dex
        beq checkSums
        inc $73
        cpx #1
        bne nextGroup
        lda #240
        sta $78
        bra nextGroup
checkSums:
        ldy #252
        .repeat 4,i
        lda ($72),y
        cmp $70+i+(i>=2)*2
        bne invalid
        iny
        .endrepeat
        sec
        rts
invalid:clc
        rts
stamp:  .incbin "tag.bin"
