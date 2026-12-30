; IRQ gate. Leave interrupts in kernel and ROM alone. No disk I/O
; until the user actually requests a stop or a quantum expires.
.include "slots.inc"
.org $1906
        pha
        jsr load
        pla
        jmp $6900
load:   lda #<gate
        ldx #>gate
fetch:  sta $46
        stx $47
        stz $f8e3
        stz $f8e4
        stz $44
        lda #$69
        sta $45
        lda #1
        sta $42
        jsr $47e9
        cmp #0
        rts
interrupt:
        lda active
        beq back
        tsx
        lda $105,x
        cmp call+2
        bcc back
        cmp #$c0
        bcs back
        lda $6639
        bne back
        lda $c000
        cmp #154
        beq save
        bit current
        bpl back
        bit $c000
        bmi save
        lda $3e7
        cmp tick
        beq back
save:   phy
        jsr load
        bne fail
        jmp $6988
fail:   ply
back:   plx
        pla
        rti
record: lda $80
        sta slo
        lda $81
        sta shi
        tsx
        inx
        inx
        stx active
        rts
active: .byte 0
slo:    .byte 0
shi:    .byte 0
tick:   .byte 0
choice: .byte 0
request:.byte 0
cursor: .byte 0
; The readers set both immediate operands on a successful window change.
.assert *=$1981,error,"unexpected tag check"
        ldx #1
        lda $664b
        and #0
        cmp #0
        jmp $5043
.res $198e-*,0
.org $19d3
        inc $3d0
        bne :+
        inc $3d1
:       rts
cleanup:stz active
        stz current
        rts
        rts
.org $1e6a
        ldx #$80
        jsr trampoline
        bra $1e83
trampoline:
        stx call+2
        jsr record
        lda #$94
        ldx #$64
call:   jsr $8000
        jmp cleanup
.res $1e83-*,$ea
.org $4cb4
        jmp interrupt
.org $6b0d
        ldx #$70
        jsr trampoline
        nop
        nop
.export active,slo,shi,tick,choice,request,cursor,fetch,call,cleanup
