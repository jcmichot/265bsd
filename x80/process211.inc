; Native C ABI. First parameter in AX, remaining words on the stack.
.macro vectorcall number, count
        sta $9f10
        stx $9f11
        tsx
        .repeat count*2,I
            lda $0103+I,x
            sta $9f12+I
        .endrepeat
        brk
        .byte number
.endmacro
.ifdef FN_envptr
        lda #$a8
        ldx #$9d
        rts
.endif
.ifdef FN_getenv
        vectorcall 71,0
        cmp #255
        beq :+
        lda $9f10
        ldx $9f11
        rts
:       lda #0
        tax
        rts
.endif
.ifdef FN_setenv
        vectorcall 72,2
        result
.endif
.ifdef FN_unsetenv
        vectorcall 73,0
        result
.endif
.ifdef FN_putenv
        vectorcall 74,0
        result
.endif
.ifdef FN_execve
        vectorcall 75,2
        result
.endif
.ifdef FN_getpgrp
        syscall 76
.endif
.macro paircall number
        sta $9f04
        tsx
        lda $0103,x
        sta $9f05
        syscall number
.endmacro
.ifdef FN_dup2
        paircall 90
.endif
.ifdef FN_setpgid
        paircall 77
.endif
.ifdef FN_killpg
        paircall 79
.endif
.ifdef FN_waitpid
        cmp #255
        bne :+
        lda #0
:       sta $9f04
        tsx
        lda $105,x
        sta $9f05
        brk
        .byte 63
        cmp #255
        beq done
        cmp #0
        beq done
        pha
        tsx
        lda $104,x
        sta $28
        lda $105,x
        sta $29
        ora $28
        beq nostatus
        lda #0
        sta ($28)
        ldy #1
        lda $9f04
        sta ($28),y
nostatus:
        pla
done:   result
.endif
