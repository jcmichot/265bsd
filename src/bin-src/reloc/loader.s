; Test loader for the existing scheduled 0407 ABI. MAIN only.
; The two fixed pages are a compatibility trampoline, not application code.
.setcpu "65C02"
.org $8000
src = $50
dst = $52
base = $54
endptr = $56
target = $58
kind = $5a
value = $5b
payload = $8200
.macro pointer zp, addr
        lda #<(addr)
        sta zp
        lda #>(addr)
        sta zp+1
.endmacro
.macro advance zp
        inc zp
        bne :+
        inc zp+1
:
.endmacro
.macro retreat zp
        lda zp
        bne :+
        dec zp+1
:       dec zp
.endmacro
        ; Leave room for the declared working set. Exercise a non-page
        ; alignment whenever the scheduler advertises an AUX window.
        pointer base, payload
.if ROOM >= $107
        lda $9f0e
        beq fixed
        inc base+1
        lda #7
        sta base
fixed:
.endif
        pointer src, payload+LENGTH+META
        ldx #0
next:
        lda src
        cmp #<(payload+LENGTH+META+RELOCS)
        bne patch
        lda src+1
        cmp #>(payload+LENGTH+META+RELOCS)
        beq move
patch:
        ; Records are offsets into the original payload followed by
        ; kind and full addend, including the low byte of HIGH references.
        ldy #0
        lda (src),y
        sta target
        iny
        lda (src),y
        clc
        adc #>payload
        sta target+1
        iny
        lda (src),y
        sta kind
        iny
        clc
        lda (src),y
        adc base
        sta value
        iny
        lda (src),y
        adc base+1
        ldy kind
        cpy #$40
        beq one
        cpy #$80
        bne low
        ldy #1
        sta (target),y
low:    lda value
one:    sta (target)
        clc
        lda src
        adc #5
        sta src
        bcc next
        inc src+1
        bra next
move:
        ; The metadata is dead now. Copy backwards for overlapping images.
        pointer src, payload+LENGTH
        clc
        lda base
        adc #<LENGTH
        sta dst
        sta endptr
        lda base+1
        adc #>LENGTH
        sta dst+1
        sta endptr+1
copy:   retreat src
        retreat dst
        lda (src)
        sta (dst)
        lda src+1
        cmp #>payload
        bne copy
        lda src
        bne copy
        ldx #<ZEROS
        ldy #>ZEROS
clear:  txa
        bne store
        tya
        beq enter
        dey
store:  lda #0
        sta (endptr)
        advance endptr
        dex
        bra clear
enter:  jmp (base)
.res payload-*,0
