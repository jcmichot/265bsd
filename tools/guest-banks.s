; Native MP1 lease on a 64-bank card. tmpfs already owns banks 41..63.
; Read one /ram hash sector into the existing guestFree scratch buffer.
; Group zero lives in AUX0, groups 1..4 in the metadata bank.
.setcpu "65C02"
.org $b8c0
        lda #1
        jsr $5ff8               ; push read operation
        ldy #9
        lda ($80),y             ; group
        bne upper
        jmp $bbf6
upper:
        asl
        adc #14
        pha
        lda $66d8               ; bankmap[8]
read:   jsr $5ff8               ; push bank
        pla
        jsr $5ff8               ; push page
        jsr $bbee               ; auxblock with the caller's buffer
        jsr $bbe5
        txa                     ; helper compared group with 1
        sbc #0                  ; group 0 starts at slot 184, others at 0
        and #184
        nop
.assert *=$b8e8,error,"unexpected directory scan size"
.org $bbf6
        lda #$60
        pha
        lda #0
        jmp read
