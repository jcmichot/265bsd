; BRK 5 mode 3 opens a directory for sequential reads only. Keep the
; original validation, permission check, and descriptor allocation.
.setcpu "65C02"
.org $b4f2
        jsr $6b00
        tax
        beq invalid
        lda $9f04
        cmp #4
        bcs invalid
        .incbin "tmp5/open.orig", 21, 19
        jsr $2379
        jsr $bb78
        ldx $9f04
        ldy #3
        jsr $bae5
        bne present
        cpx #3
        bne $b5a2
invalid:ldx #0
        jmp $b82e
directory:
        lda $9f04
        cmp #3
        bne denied
        stz $9f04
        bra $b565
present:cpx #2
        beq invalid
        .incbin "tmp5/open.orig", 75, 16
        jsr $2379
        jsr $600e
        jsr $5bbd
        txa
        and #$40
        bne directory
        lda $9f04
        cmp #3
        bne $b565
denied: jsr $5ac3
        bra invalid
.res $b565-*, $ea
