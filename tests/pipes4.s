; Close standard descriptors on this private process. Four simultaneous
; pipes must then occupy descriptors 0 through 7 in consecutive pairs.
.setcpu "65C02"
.segment "CODE"
.macro call n
        brk
        .byte n
.endmacro
.repeat 3, fd
        lda #fd
        sta $9f04
        call 6
.endrepeat
.repeat 4, p
        call 42
        cmp #(2*p)
        bne done
        lda $9f04
        cmp #(2*p+1)
        bne done
.endrepeat
        ldx #0
loop:   lda msg,x
        beq done
        phx
        jsr $0300
        plx
        inx
        bra loop
done:   jmp $0306
msg:    .asciiz "FOUR-OK"
