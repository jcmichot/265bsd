; Native BRK probe. The child must inherit the demo account from its parent.
.setcpu "65C02"
.segment "CODE"
.macro syscall n
        brk
        .byte n
.endmacro
        syscall 2
        cmp #0
        beq child
        sta $9f04
        syscall 7
        jmp $0306
child:  syscall 24
        cmp #100
        bne fail
        syscall 47
        cmp #20
        bne fail
        ldx #0
loop:   lda message,x
        beq fail
        phx
        jsr $0300
        plx
        inx
        bra loop
fail:   jmp $0306
message: .asciiz "CHILD-OK"
