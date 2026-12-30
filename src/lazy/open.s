; BRK open with mode 4 means read-only and a pathname in DATA.
.setcpu "65C02"
.org $b4f2
        ldx #$10
        lda $9f04
        cmp #4
        bcc regular
        beq mode
        cmp #7
        bne invalid
mode:   and #3
        sta $9f04
        ldx #$80
regular:jsr $6b04
        beq invalid
        lda $6524
        jsr $ba62
        jsr call
        jsr $bb78
        ldx $9f04
        ldy #3
        jsr $bae5
        bne present
        cpx #3
        bne $b5a2
invalid:jmp $b391
directory:
        cpx #3
        bne denied
        stz $9f04
        bra $b565
present:cpx #2
        beq invalid
        jsr $ba0a
        jsr call
        jsr $600e
        jsr $bb54
        ldx $9f04
        and #$40
        bne directory
        cpx #3
        bne $b565
denied: jsr $5ac3
        bra invalid
call:   pha
        lda ($80)
        sta $65c2
        jsr $bb54
        sta $65c3
        pla
        jmp $2379
.res $b565-*, $ea
