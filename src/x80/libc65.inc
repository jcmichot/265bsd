.ifndef PCCOUT
PCCOUT = $0300
.endif
; Chaque membre de libc.a est indépendant de sa position.
; Les appels BRK utilisent les champs du processus à partir de $9F04.
.if .defined(FN_puts) .or .defined(FN_puts80)
        sta $28
        stx $29
loop:   lda ($28)
        beq newline
        jsr PCCOUT
        inc $28
        bne loop
        inc $29
        bra loop
newline:lda #10
        jmp PCCOUT
.endif
.ifdef FN_putchar
        pha
        jsr PCCOUT
        pla
        ldx #0
        rts
.endif
.ifdef FN_exit
        sta $9f04
        brk
        .byte 60
.endif
.macro syscall num
        brk
        .byte num
        ldx #0
        cmp #255
        bne :+
        dex
:       rts
.endmacro
.ifdef FN_getpid
        syscall 20
.endif
.ifdef FN_getppid
        syscall 66
.endif
.ifdef FN_fork
        syscall 2
.endif
.ifdef FN_wait
        syscall 7
.endif
.ifdef FN_close
        sta $9f04
        syscall 6
.endif
.include "x80/io161.inc"
.ifdef FN_sync
        syscall 36
.endif
; Multiply A/X by $28:$29 modulo 65536. Only the low byte of
; lhs * rhs.high survives the final shift by eight bits.
.ifdef FN_mul16
        sta $2a
        stx $2b
        lda #0
        ldy $29
        beq low
        ldx #8
high:   asl
        asl $29
        bcc skip
        clc
        adc $2a
skip:   dex
        bne high
low:    sta $2d
        lda #0
        ldx $28
        beq done
; Keep the low product in A. Small multipliers need just as many
; iterations as their significant bits, with no trailing shift.
next:   lsr $28
        bcc shift
        clc
        adc $2a
        tay
        lda $2d
        adc $2b
        sta $2d
        tya
shift:  ldx $28
        beq done
        asl $2a
        rol $2b
        bra next
done:   ldx $2d
        rts
.endif
.include "x80/runtime161.inc"
.include "out/ctype.inc"

.include "x80/memory161.inc"
.include "x80/wide.inc"
.include "x80/real.inc"
.include "x80/double.inc"
; Preserve the caller's return address and the complete argument list.
.ifdef FN_indcall
        jmp ($28)
.endif

; utoa(unsigned value, char *out, int base). The first argument arrives
; in AX. Reverse the digits on the hardware stack, then append NUL.
.ifdef FN_utoa
        sta $28
        stx $29
        tsx
        lda $103,x
        sta $2a
        lda $104,x
        sta $2b
        lda $106,x
        bne invalid
        lda $105,x
        cmp #2
        bcc invalid
        cmp #37
        bcs invalid
        sta $2c
        stz $2d
digit:  lda #0
        ldx #16
divide: asl $28
        rol $29
        rol
        cmp $2c
        bcc skip
        sbc $2c
        inc $28
skip:   dex
        bne divide
        cmp #10
        bcc decimal
        adc #6                  ; carry set, add seven for A..Z
decimal:clc
        adc #'0'
        pha
        inc $2d
        lda $28
        ora $29
        bne digit
        ldy #0
pop:    pla
        sta ($2a),y
        iny
        dec $2d
        bne pop
        bra finish
invalid:ldy #0
finish: lda #0
        sta ($2a),y
        lda $2a
        ldx $2b
        rts
.endif

; strtoul(const char *s, char **end, int base).
; $28 cursor, $2a original, $2c endptr, $2e radix, $2f sign,
; $30..33 result, $34..37 multiplicand, $38 any, $39 overflow.
; The return convention is A:X:$32:$33, least significant byte first.
; No internal absolute branches. Library members are position independent.
.ifdef FN_strtoul
        sta $28
        sta $2a
        stx $29
        stx $2b
        tsx
        lda $103,x
        sta $2c
        lda $104,x
        sta $2d
        stz $2f
        stz $30
        stz $31
        stz $32
        stz $33
        stz $38
        stz $39
        lda $106,x
        bne badbase
        lda $105,x
        cmp #1
        beq badbase
        cmp #37
        bcc radix
badbase:lda #0
        sta $2e                 ; no digit can match
        bra scan
radix:  sta $2e
space:  lda ($28)
        cmp #32
        beq advance
        cmp #9
        bcc sign
        cmp #14
        bcs sign
advance:inc $28
        bne space
        inc $29
        bra space
sign:   cmp #'-'
        bne plus
        inc $2f
        bra aftersign
plus:   cmp #'+'
        bne prefix
aftersign:
        inc $28
        bne prefix
        inc $29
prefix: lda ($28)
        cmp #'0'
        bne ordinary
        lda $2e
        beq hexprefix
        cmp #16
        bne scan
hexprefix:
        ldy #1
        lda ($28),y
        ora #32
        cmp #'x'
        bne octal
        iny
        lda ($28),y
        cmp #'0'
        bcc octal
        cmp #'9'+1
        bcc hex
        ora #32
        cmp #'a'
        bcc octal
        cmp #'f'+1
        bcs octal
hex:    lda #16
        sta $2e
        clc
        lda $28
        adc #2
        sta $28
        bcc scan
        inc $29
        bra scan
octal:  lda $2e
        bne scan
        lda #8
        bra setbase
ordinary:
        lda $2e
        bne scan
        lda #10
setbase:sta $2e
scan:   lda ($28)
        cmp #'0'
        bcc done
        cmp #'9'+1
        bcc number
        ora #32
        cmp #'a'
        bcc done
        cmp #'z'+1
        bcs done
        sec
        sbc #'a'-10
        bra check
number: sec
        sbc #'0'
check:  cmp $2e
        bcs done
        sta $38
        ldx #3
copy:   lda $30,x
        sta $34,x
        stz $30,x
        dex
        bpl copy
        lda $38
        sta $30
        lda #1
        sta $38
        ldy $2e
multiply:
        clc
        .repeat 4, byteIndex
        lda $30+byteIndex
        adc $34+byteIndex
        sta $30+byteIndex
        .endrepeat
        bcc next
        lda #1
        sta $39
next:   dey
        bne multiply
        inc $28
        bne scan
        inc $29
        bra scan
done:   lda $38
        bne endpoint
        lda $2a
        sta $28
        lda $2b
        sta $29
endpoint:
        lda $2c
        ora $2d
        beq result32
        lda $28
        sta ($2c)
        ldy #1
        lda $29
        sta ($2c),y
result32: lda $39
        beq signed
        lda #255
        sta $32
        sta $33
        tax
        rts
signed: lda $2f
        beq positive
        sec
        lda #0
        sbc $30
        sta $30
        lda #0
        sbc $31
        sta $31
        lda #0
        sbc $32
        sta $32
        lda #0
        sbc $33
        sta $33
positive:
        lda $30
        ldx $31
        rts
.endif

; PCC native ABI. First pointer in AX, second operand on page one.
; Relative branches keep both routines position independent.
.if .defined(FN_strrchr) .or .defined(FN_rindex)
        sta $28
        stx $29
        tsx
        stz $2a
        stz $2b
scan:   lda ($28)
        cmp $103,x
        bne next
        lda $28
        sta $2a
        lda $29
        sta $2b
next:   lda ($28)
        beq done
        inc $28
        bne scan
        inc $29
        bra scan
done:   lda $2a
        ldx $2b
        rts
.endif
.ifdef FN_strstr
        sta $28
        stx $29
        tsx
start:  lda $28
        sta $2a
        lda $29
        sta $2b
        lda $103,x
        sta $2c
        lda $104,x
        sta $2d
match:  lda ($2c)
        beq found
        cmp ($2a)
        bne advance
        inc $2a
        bne :+
        inc $2b
:       inc $2c
        bne match
        inc $2d
        bra match
advance:lda ($28)
        beq miss
        inc $28
        bne start
        inc $29
        bra start
miss:   tax
        rts
found:  lda $28
        ldx $29
        rts
.endif
.include "x80/curses.inc"
.include "x80/v7lib.inc"
.include "x80/process211.inc"
.include "x80/arena.inc"
