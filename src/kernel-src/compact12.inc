; Private cc65 fastcall entry points. Only callers audited in relax.py use
; these routines. User programs retain the full cc65 library.
.segment "CODE"
.importzp ptr3, ptr4
.export decimal12, parse12, name12, append12

; Decimal u16 conversion. All callers ignore the return pointer.
.proc decimal12
        jsr popax
        sta ptr3
        stx ptr3+1
        jsr popax
        stx ptr4+1
        ldx #8
        ldy #0
next:   sta ptr4
        lda #'0'
        sta (ptr3),y
again:  sec
        lda ptr4
        sbc powers,x
        pha
        lda ptr4+1
        sbc powers+1,x
        bcc finish
        sta ptr4+1
        pla
        sta ptr4
        lda (ptr3),y
        ina
        sta (ptr3),y
        bra again
finish: pla
        tya
        bne emit
        cpx #0
        beq emit
        lda (ptr3),y
        cmp #'0'
        beq skip
emit:   iny
skip:   lda ptr4
        dex
        dex
        bpl next
        lda #0
        sta (ptr3),y
        rts
powers: .word 1,10,100,1000,10000
.endproc

; Shell exit status and PID are both bytes. Accumulate modulo 256.
.proc parse12
        sta ptr3
        stx ptr3+1
        stz ptr4
        ldy #0
space:  lda (ptr3),y
        iny
        cmp #' '
        beq space
        cmp #9
        bcc sign
        cmp #14
        bcc space
sign:   pha
        cmp #'-'
        beq more
        cmp #'+'
        beq more
        dey
more:   lda (ptr3),y
        sec
        sbc #'0'
        cmp #10
        bcs end
        sta ptr4+1
        lda ptr4
        asl
        sta ptr4
        asl
        asl
        clc
        adc ptr4
        clc
        adc ptr4+1
        sta ptr4
        iny
        bne more
end:    pla
        cmp #'-'
        bne positive
        lda #0
        sbc ptr4
        rts
positive:
        lda ptr4
        rts
.endproc

; Task names are padded to eleven bytes. Path components are bounded
; by the V7 path buffer. Neither caller uses the return pointer.
name12: jsr pair12
:       lda (ptr3),y
        beq pad12
        sta (ptr4),y
        iny
        dex
        bne :-
        rts
pad12:  sta (ptr4),y
        iny
        dex
        bne pad12
        rts
append12:
        jsr pair12
:       lda (ptr4)
        beq copy12
        inc ptr4
        bne :-
        inc ptr4+1
        bra :-
copy12: cpx #0
        beq term12
:       lda (ptr3),y
        beq term12
        sta (ptr4),y
        iny
        dex
        bne :-
term12: lda #0
        sta (ptr4),y
        rts
pair12: pha
        jsr popax
        sta ptr3
        stx ptr3+1
        jsr popax
        sta ptr4
        stx ptr4+1
        plx
        ldy #0
        rts
