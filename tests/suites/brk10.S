// LLVM register file and software stack are entirely private to the task.
.section .entry,"ax",@progbits
.globl start,leave,getfd,putfd,openfd,closefd
start:
 jmp enter
 .byte 0,0,0
enter:
 stz __rc0
 lda #157
 sta __rc1
 jsr entry
leave:
 sta 0x9f04
 .byte 0,60,0,1
getfd:
 .byte 0,3
 rts
putfd:
 .byte 0,4
 rts
openfd:
 .byte 0,5
 rts
closefd:
 .byte 0,6
 rts
