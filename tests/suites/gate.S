// X80 passes receive Xapi in A/X. Share the cc65 software stack pointer.
// Keep separate images of the resident and LLVM pseudo-registers.
.section .entry,"ax",@progbits
.globl start
start:
 jmp enter
 .byte 0,0,0
#ifdef SCANNER
 .incbin "scanner.base"
#endif
enter:
#ifdef C2_WINDOW
 // C2 uses $0a00 for output and $0f00 for the assembly handoff.
 phx
 ldx #0
clearC2:
 stz $0c00,x
 inx
 bne clearC2
 plx
#endif
 sta os
 stx os+1
 jsr exchange
 jsr launch
 pha
 jsr exchange
 pla
 ldx #0
 rts
exchange:
 ldx #29
again:
 lda $a0,x
 ldy shadow,x
 sta shadow,x
 sty $a0,x
 dex
 bpl again
 rts

// The last parameter goes in A/X. Earlier ones are packed on the
// software stack in reverse order. The cc65 callee cleans them up.
.globl invoke
invoke:
 ldy countBytes
 beq call
 sec
 lda $80
 sbc countBytes
 sta $80
 bcs copy
 dec $81
copy:
 dey
 lda params,y
 sta ($80),y
 tya
 bne copy
call:
 lda lastArg
 ldx lastArg+1
 jsr indirect
 sta answer
 stx answer+1
 lda $82
 sta answer+2
 lda $83
 sta answer+3
 rts
indirect:
 jmp (targetAPI)
.section .bss,"aw",@nobits
shadow: .space 30
