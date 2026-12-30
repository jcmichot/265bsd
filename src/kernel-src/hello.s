.setcpu "65C02"
.segment "CODE"
        ldx #0
loop:   lda msg,x
        beq done
        phx
        jsr $0300
        plx
        inx
        bra loop
done:   jmp $0306
msg:    .asciiz "HELLO FROM DISK"
