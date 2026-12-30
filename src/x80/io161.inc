; Native system calls. A is the 8-bit result of BRK, $ff denotes failure.
.macro result
        ldx #0
        cmp #255
        bne :+
        dex
:       rts
.endmacro
.if .defined(FN_open) .or .defined(FN_unlink) .or .defined(FN_mkdir) .or .defined(FN_rmdir) .or .defined(FN_creat) .or .defined(FN_mkfifo)
        sta $28
        stx $29
        ldy #0
loop:   lda ($28),y
        sta $9f10,y
        beq ready
        iny
        cpy #48
        bne loop
        lda #255
        tax
        rts
ready:
.ifdef FN_mkfifo
        brk
        .byte 78
.elseif .defined(FN_unlink) .or .defined(FN_mkdir) .or .defined(FN_rmdir)
.ifdef FN_mkdir
        lda #1
        sta $9f04
.elseif .defined(FN_rmdir)
        lda #2
        sta $9f04
.else
        stz $9f04
.endif
        brk
        .byte 62
.else
.ifdef FN_creat
        lda #1
.else
        tsx
        lda $103,x
.endif
        sta $9f04
        brk
        .byte 5
.endif
        result
.endif
.if .defined(FN_read) .or .defined(FN_write)
; Short transfers of up to 128 bytes, matching the kernel buffer.
        sta $9f04
        tsx
        lda $103,x
        sta $28
        lda $104,x
        sta $29
        lda $106,x
        bne full
        lda $105,x
        cmp #128
        bcc ready
full:   lda #128
ready:  sta $9f05
.ifdef FN_write
        tay
        beq send
loop:   dey
        lda ($28),y
        sta $9f80,y
        cpy #0
        bne loop
send:   brk
        .byte 4
.else
        brk
        .byte 3
        cmp #255
        beq done
        tay
        beq done
        pha
loop:   dey
        lda $9f80,y
        sta ($28),y
        cpy #0
        bne loop
        pla
done:
.endif
        result
.endif
.ifdef FN_getchar
        stz $9f04
        lda #1
        sta $9f05
        brk
        .byte 3
        cmp #1
        bne eof
        lda $9f80
        ldx #0
        rts
eof:    lda #255
        tax
        rts
.endif
.ifdef FN_printf
; Small printf. $28 format, $2a value, $2c argument offset, $2d radix.
; Only relative branches and a fixed kernel vector are used.
        sta $28
        stx $29
        tsx
        inx
        inx
        inx
        stx $2c
        stz $30
        stz $31
next:   lda ($28)
        beq finish
        inc $28
        bne :+
        inc $29
:       cmp #37
        beq format
out:    jsr PCCOUT
        inc $30
        bne next
        inc $31
        bra next
finish: lda $30
        ldx $31
        rts
format: lda ($28)
        beq finish
        inc $28
        bne :+
        inc $29
:       cmp #37
        beq out
        tay
        ldx $2c
        lda $100,x
        sta $2a
        lda $101,x
        sta $2b
        inx
        inx
        stx $2c
        cpy #'c'
        bne :+
        lda $2a
        bra out
:       cpy #'s'
        bne numeric
string: lda ($2a)
        beq next
        jsr PCCOUT
        inc $30
        bne :+
        inc $31
:       inc $2a
        bne string
        inc $2b
        bra string
numeric:
        bra convert
resume: bra next
convert:
        lda #10
        cpy #'x'
        bne :+
        lda #16
:       cpy #'o'
        bne :+
        lda #8
:       sta $2d
        cpy #'d'
        bne digits
        bit $2b
        bpl digits
        lda #'-'
        jsr PCCOUT
        inc $30
        bne :+
        inc $31
:       sec
        lda #0
        sbc $2a
        sta $2a
        lda #0
        sbc $2b
        sta $2b
digits: lda #0
        pha
divide: ldx #16
        lda #0
shift:  asl $2a
        rol $2b
        rol
        cmp $2d
        bcc :+
        sbc $2d
        inc $2a
:       dex
        bne shift
        cmp #10
        bcc :+
        adc #38
:       clc
        adc #'0'
        pha
        lda $2a
        ora $2b
        bne divide
print:  pla
        bne :+
        bra again
:       jsr PCCOUT
        inc $30
        bne print
        inc $31
        bra print
; A long relative jump via a BRK-free branch island follows.
again:  bra resume
.endif
