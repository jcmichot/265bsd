; Share the V7 write call between emit(char) and BRK write(1,buf,n).
.setcpu "65C02"
.org $1100
        jsr $238d
        beq console
        lda $80                 ; emit saved its byte at the cc65 stack top
        ldx $81
        ldy #1
        jsr write
        jmp $5ab4
write:  phy                     ; keep the expected count across the callback
        phy
        pha
        phx
        jsr $22e3
        ldy #15
        jsr $6026               ; filesystem->write
        lda $65c9
        ldx $65ca
        jsr $600e               ; inode
        lda $65ce
        jsr $21c1
        jsr $5c93               ; 32-bit file offset
        plx
        pla
        jsr $231a               ; buffer
        ldy #8
        lda ($80),y
        sta $65c2
        iny
        lda ($80),y
        sta $65c3
        pla
        jsr $2379               ; call and pop the function pointer
        ply
        cpx #0
        bne short
        sta $88
        cpy $88
        bne short
        clc
        adc $65cb
        sta $65cb
        bcc done
        inc $65cc
        bne done
        inc $65cd
        bne done
        inc $65ce
done:   rts
short:  jmp $237f
.res $116a-*, $ea
console:
.org $ad48
        jsr $238d
        bne redirected
        ldy #3
        lda #0
loop:   sta ($80),y
        tax
        lda $9f80,x
        jsr $1023
        ldy #3
        lda ($80),y
        inc a
        iny
        cmp ($80),y
        dey
        bcc loop
        iny
        jmp $b17f
redirected:
        ldy $9f05
        jmp batch
.res $ad6f-*, $ea
.org $bfea
batch:
        lda #$80
        ldx #$9f
        jsr write
        lda $65cf
        beq success
        jmp $bd91
success:
        ldy #4
        jmp $b17f
.res $c000-*, $ea
