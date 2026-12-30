; One child per parent. None exits before the last fork fails.
.setcpu "65C02"
.segment "CODE"
.macro call n
        brk
        .byte n
.endmacro
next:   call 2
        cmp #255
        beq full
        cmp #0
        beq child
        sta $9f04
        call 7
        jmp $0306
child:  inc depth
        bra next
full:   lda depth
        cmp #64
        bne done
        call 24
        cmp #100
        bne done
        call 47
        cmp #20
        bne done
        ldx #0
loop:   lda msg,x
        beq done
        phx
        jsr $0300
        plx
        inx
        bra loop
done:   jmp $0306
depth:  .byte 1
msg:    .asciiz "SLOTS-64-OK"
