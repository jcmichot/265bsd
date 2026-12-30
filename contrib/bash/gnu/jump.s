; Nonlocal transfers bypass the normal mp_call return gate.
.ifndef DIRECT_COUNT
.import __setjmp, _longjmp
.endif
.importzp ptr1, sp
.export _mp_savejmp, _mp_restorejmp
.segment "CODE"
_mp_savejmp:
        sta ptr1
        stx ptr1+1
        ldy #5
        lda mp_current
        sta (ptr1),y
        iny
        lda mp_current+1
        sta (ptr1),y
 .ifdef DIRECT_COUNT
        ; The immediate caller is the short-vector relay. Save the
        ; code PC from its parallel slot, before another call reuses it.
        lda sp
        sta (ptr1)
        ldy #1
        lda sp+1
        sta (ptr1),y
        tsx
        txa
        clc
        adc #2
        iny
        sta (ptr1),y
        lda $7b01,x
        iny
        sta (ptr1),y
        lda $7b02,x
        iny
        sta (ptr1),y
        lda #0
        tax
        rts
 .else
        lda ptr1
        jmp __setjmp
 .endif
_mp_restorejmp:
        pha
        phx
        lda (sp)
        sta ptr1
        ldy #1
        lda (sp),y
        sta ptr1+1
        ldy #6
        lda (ptr1),y
        tax
        dey
        lda (ptr1),y
        jsr select
        plx
        pla
 .ifdef DIRECT_COUNT
        sta savedA
        stx savedX
        ora savedX
        bne :+
        inc savedA
:       lda (ptr1)
        sta sp
        ldy #1
        lda (ptr1),y
        sta sp+1
        iny
        lda (ptr1),y
        tax
        txs
        iny
        lda (ptr1),y
        sta target+2
        iny
        lda (ptr1),y
        sta target+3
        lda savedA
        ldx savedX
        jmp $9b0f
 .else
        jmp _longjmp
 .endif
