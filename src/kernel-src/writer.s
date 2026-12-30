.setcpu "65C02"
.segment "CODE"
        ldx #0
loop:   lda msg,x
        phx
        jsr $030c
        plx
        jsr $0303
        lda msg,x
        beq done
        inx
        bra loop
done:   jmp $0306
msg:    .asciiz "pipe works"
