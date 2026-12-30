; 0.27.39 hybrid kernel. Split a reservation at the free-list sentinel.
; The next allocator call refills the list before taking new credit.
; Never consume the last available block speculatively.
.setcpu "65C02"
.segment "CREDIT"
.org $564b
credit=$68b6
count=$f6e9
free=$f887
        lda credit
        beq plan
        dec credit
        rts
plan:   lda $665c
        beq single
        jsr $554b
        cmp #11
        bcs single
        jsr clamp
        beq single
        dec
fits:   cmp free
        bcs single
        sta credit
        lda count
        pha
        sec
        sbc credit
        sta count
        lda free
        pha
        sbc credit
        sta free
        jsr $2d15
        tay
        pla
        sta free
        pla
        sta count
        tya
        rts
single: jmp $2d15
.segment "AUX"
.org $51e7
; Save the supplied address in ZP directly. Keep direction and bank
; statistics in the same ABI as the original Language Card transfer.
        ldy #2
        pha
        lda ($80),y
        sta $74
        dec
        bne save
        pla
        sta $72
        stx $73
        stz $70
        lda ($80)
        sta $71
        ldx #12
        bra stats
save:   pla
        sta $70
        stx $71
        stz $72
        lda ($80)
        sta $73
        ldx #16
stats:  jsr $51b0
        dey ; Y still equals two after the statistics update
        lda ($80),y
        pha
        asl
        tax
        inc $f02b,x
        bne :+
        inc $f02c,x
:       jsr $5ad1
        pla
        jmp $4964


.segment "EXTRA"
.org $554b
        lda $6647
        lsr
        rts
.segment "LIMIT"
.org $68b8
clamp:  cmp count
        bcc $68b2 ; shared RTS at end of network gate
        jmp fetchCount
.segment "COUNT"
.org $3edc
fetchCount:
        lda count
        rts
