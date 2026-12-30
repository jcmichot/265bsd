; Research Unix V7 libc, 65C02 implementations for the PCC calling convention.
; Sources in contrib/v7/libc. BRK entries use the 2.65BSD syscall numbers.
.ifdef FN_dup
        sta $9f04
        syscall 41
.endif
.ifdef FN_kill
        sta $9f04
        tsx
        lda $103,x
        sta $9f05
        syscall 37
.endif
.ifdef FN_pipe
        sta $28
        stx $29
        brk
        .byte 42
        cmp #255
        beq failed
        sta ($28)
        ldy #2
        lda $9f04
        sta ($28),y
        lda #0
        dey
        sta ($28),y
        ldy #3
        sta ($28),y
failed: tax
        rts
.endif
.ifdef FN_isatty
        cpx #0
        bne no
        cmp #2
        bcs no
        pha
        lda #3
        sta $9f04
        brk
        .byte 65
        tax
        pla
        bne stdout
        lda $9f80
        bne no
        lda #1
        bra done
stdout: txa
        bra done
no:     lda #0
done:   ldx #0
        rts
.endif
; Reserve five bytes immediately after the 160-byte argument area.
; This state is saved with each process. The initial V7 seed is one.
.ifdef FN_srand
        sta $9da0
        stx $9da1
        stz $9da2
        stz $9da3
        lda #1
        sta $9da4
        ldx #0
        rts
.endif
.ifdef FN_rand
        lda $9da4
        bne ready
        inc $9da4
        inc $9da0
ready:
        ; randx = 1103515245 * randx + 12345 (modulo 2^32).
        .repeat 4,I
        lda #<(1103515245 >> (8*I))
        sta $28+I
        lda #<(12345 >> (8*I))
        sta $2c+I
        .endrepeat
        ldy #32
again:  lsr $9da3
        ror $9da2
        ror $9da1
        ror $9da0
        bcc shift
        clc
        .repeat 4,I
        lda $2c+I
        adc $28+I
        sta $2c+I
        .endrepeat
shift:  asl $28
        rol $29
        rol $2a
        rol $2b
        dey
        bne again
        .repeat 4,I
        lda $2c+I
        sta $9da0+I
        .endrepeat
        and #127
        tax
        lda $2e
        rts
.endif
.if .defined(FN_swab) .or .defined(FN_l3tol) .or .defined(FN_ltol3)
        ; First argument in AX, second and third stacked.
        sta $28
        stx $29
        tsx
        lda $103,x
        sta $2a
        lda $104,x
        sta $2b
        lda $105,x
        sta $2c
        lda $106,x
        bmi done
        sta $2d
.ifdef FN_swab
        lsr $2d
        ror $2c
.endif
loop:   lda $2c
        ora $2d
        beq done
.ifdef FN_swab
        ldy #1
        lda ($28),y
        tax
        lda ($28)
        sta ($2a),y
        txa
        sta ($2a)
        lda #2
        ldx #2
.else
        ; V7 disk order is bits 16..23, 0..7, 8..15.
.ifdef FN_ltol3
        ldy #2
        lda ($2a),y
        sta ($28)
        lda ($2a)
        dey
        sta ($28),y
        lda ($2a),y
        iny
        sta ($28),y
        lda #3
        ldx #4
.else
        ldy #1
        lda ($2a),y
        sta ($28)
        iny
        lda ($2a),y
        dey
        sta ($28),y
        iny
        lda ($2a)
        sta ($28),y
        iny
        lda #0
        sta ($28),y
        lda #4
        ldx #3
.endif
.endif
        clc
        adc $28
        sta $28
        bcc :+
        inc $29
:       txa
        clc
        adc $2a
        sta $2a
        bcc :+
        inc $2b
:       lda $2c
        bne :+
        dec $2d
:       dec $2c
        bra loop
done:   lda #0
        tax
        rts
.endif
.ifdef FN_atol
        sta $28
        stx $29
        stz $2a
        stz $30
        stz $31
        stz $32
        stz $33
        ldy #0
space:  lda ($28),y
        cmp #32
        beq skip
        cmp #9
        bne sign
skip:   iny
        bne space
        inc $29
        bra space
sign:   cmp #45
        bne plus
        inc $2a
        bra advance
plus:   cmp #43
        bne digit
advance:iny
        bne digit
        inc $29
digit:  lda ($28),y
        sec
        sbc #48
        cmp #10
        bcs end
        sta $2b
        ; Ten times the accumulator is eight times plus twice.
        .repeat 3,I
        asl $30
        rol $31
        rol $32
        rol $33
        .if I = 0
        .repeat 4,J
        lda $30+J
        sta $2c+J
        .endrepeat
        .endif
        .endrepeat
        clc
        .repeat 4,I
        lda $30+I
        adc $2c+I
        sta $30+I
        .endrepeat
        clc
        lda $30
        adc $2b
        sta $30
        bcc advance
        inc $31
        bne advance
        inc $32
        bne advance
        inc $33
        bra advance
end:    lda $2a
        beq positive
        sec
        .repeat 4,I
        lda #0
        sbc $30+I
        sta $30+I
        .endrepeat
positive:
        lda $30
        ldx $31
        rts
.endif
; The kernel retries BRK 35 on the next scheduling pass. Break a long
; delay into chunks shorter than the signed wakeAt comparison interval.
.ifdef FN_sleep
        sta $28
        stx $29
again:  lda $28
        ora $29
        beq complete
        lda #250
        ldx $29
        bne waitpart
        cmp $28
        bcc waitpart
        lda $28
waitpart:
        sta $9f04
        sta $2a
        brk
        .byte 35
        cmp #0
        bne interrupted
        sec
        lda $28
        sbc $2a
        sta $28
        bcs again
        dec $29
        bra again
interrupted:
        lda $28
        ldx $29
        rts
complete:
        ldx #0
        rts
.endif
.ifdef FN_alarm
        cpx #0
        bne invalid
        cmp #255
        beq invalid
        sta $9f04
        syscall 27
invalid:
        lda #255
        tax
        rts
.endif
.ifdef FN_time
        sta $28
        stx $29
        brk
        .byte 13
        cmp #0
        bne missing
        ldy #3
time_copy:   lda $9f80,y
        sta $30,y
        dey
        bpl time_copy
        lda $28
        ora $29
        beq time_result
        ldy #3
time_store:  lda $30,y
        sta ($28),y
        dey
        bpl time_store
time_result: lda $30
        ldx $31
        rts
missing:
        lda #255
        sta $32
        sta $33
        tax
        rts
.endif
