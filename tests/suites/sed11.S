// Retain only this loader while replacing the compiler by the executor.
// The X80 cc65 stack has already been restored by exchange().
 bne sedError
 sec
 lda $80
 sbc #8
 sta $80
 bcs sedFrame
 dec $81
sedFrame:
 ldy #7
sedCopy:
 lda sedArgs,y
 sta ($80),y
 dey
 bpl sedCopy
 lda #0
 ldx #$2c
 jsr sedRead
 cmp #0
 bne sedError
 cpx #$2c
 bne sedError
 // Zero the executor BSS locally instead of reading 23 pages of zeros.
 ldx #0
sedZero:
 .irp page,0x9d00,0x9e00,0x9f00,0xa000,0xa100,0xa200,0xa300,0xa400,0xa500,0xa600,0xa700,0xa800,0xa900,0xaa00,0xab00,0xac00,0xad00,0xae00,0xaf00,0xb000,0xb100,0xb200,0xb300
 stz \page,x
 .endr
 inx
 bne sedZero
 lda sedApi
 ldx sedApi+1
 jmp $7100
sedError:
 lda #2
 ldx #0
 rts
sedRead:
 jmp (readfn)
.globl readfn,runner
readfn: .word 0
sedApi: .word 0
sedArgs: .word $7100,0,0
runner: .word 0
