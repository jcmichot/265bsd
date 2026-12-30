; PCC passes the first word in A/X, then words above the return address.
; No absolute code references: archive members remain relocatable.
.macro memcall op, words
        sta $9f10
        stx $9f11
        tsx
        .repeat words*2, I
            lda $0103+I,x
            sta $9f12+I
        .endrepeat
        lda #op
        sta $9f04
        brk
        .byte 70
        cmp #255
        beq :+
        lda $9f1a
        ldx $9f1b
        rts
:
        .if op < 4 .or op = 6 .or op = 11
            lda #0
        .endif
        tax
        rts
.endmacro
.ifdef FN_malloc
        memcall 0, 0
.endif
.ifdef FN_free
        memcall 1, 0
.endif
.ifdef FN_calloc
        memcall 2, 1
.endif
.ifdef FN_realloc
        memcall 3, 1
.endif
.ifdef FN_brk
        memcall 4, 0
.endif
.ifdef FN_sbrk
        memcall 5, 0
.endif
.ifdef FN_xmallocram
        memcall 11, 1
.endif
.ifdef FN_xmalloc
        memcall 6, 1
.endif
.ifdef FN_xfree
        memcall 7, 0
.endif
.ifdef FN_xread
        memcall 8, 4
.endif
.ifdef FN_xwrite
        memcall 9, 4
.endif
.ifdef FN_xram
        memcall 10, 0
.endif
; Save the stack pointer and the return address. Only valid while the
; function containing setjmp is active. No signal mask is saved.
.ifdef FN_setjmp
        sta $28
        stx $29
        tsx
        txa
        sta ($28)
        ldy #1
        lda $101,x
        sta ($28),y
        iny
        lda $102,x
        sta ($28),y
        lda #0
        tax
        rts
.endif
.ifdef FN_longjmp
        sta $28
        stx $29
        tsx
        lda $103,x
        sta $2a
        lda $104,x
        sta $2b
        ora $2a
        bne restore
        inc $2a
restore:lda ($28)
        tax
        txs
        ldy #1
        lda ($28),y
        sta $101,x
        iny
        lda ($28),y
        sta $102,x
        lda $2a
        ldx $2b
        rts
.endif
