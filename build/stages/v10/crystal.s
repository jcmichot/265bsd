; X80 CS8900A. Rebind the absolute I/O operands once per invocation.
.setcpu "65C02"
.import popax, _frame
.importzp ptr1,tmp1,tmp2
.export _bindCrystal,_csRead,_csWrite,_csSum
.code
_bindCrystal:
        sta lowIn+1
        sta lowOut+1
        sta lastIn+1
        sta lastOut+1
        inc a
        sta highIn+1
        sta highOut+1
        rts

; AX is the exact byte count. Preserve odd tails without extra I/O.
.macro transfer entry, low, high, tail, reading
.local page, pair, limit, next, done
entry:  sta limit+1
        stx pages
        and #1
        sta odd
        lda limit+1
        and #$fe
        sta limit+1
        lda #<_frame
        sta ptr1
        lda #>_frame
        sta ptr1+1
        ldy #0
page:   ldx pages
        bne pair
limit:  cpy #0
        beq done
pair:
.if reading
low:    lda $c000
        sta (ptr1),y
        iny
high:   lda $c001
        sta (ptr1),y
.else
        lda (ptr1),y
low:    sta $c000
        iny
        lda (ptr1),y
high:   sta $c001
.endif
        iny
        beq next
        cpx #0
        bne pair
        bra limit
next:   inc ptr1+1
        dec pages
        bra page
done:   lda odd
        beq :+
.if reading
tail:   lda $c000
        sta (ptr1),y
.else
        lda (ptr1),y
tail:   sta $c000
.endif
:       rts
.endmacro
transfer _csRead,lowIn,highIn,lastIn,1
transfer _csWrite,lowOut,highOut,lastOut,0

; Return the folded network-order sum, before complement and pseudo-header.
; ADC uses little-endian pairs. Swap once upon return.
_csSum:
        sta remain
        stx pages
        jsr popax
        sta ptr1
        stx ptr1+1
        stz tmp1
        stz tmp2
        ldy #0
        ldx pages
        beq partial
        clc
pageSum:
        .repeat 4
        lda (ptr1),y
        adc tmp1
        sta tmp1
        iny
        lda (ptr1),y
        adc tmp2
        sta tmp2
        iny
        .endrepeat
        bne pageSum
        inc ptr1+1
        dex
        bne pageSum
        jsr fold
partial:
        lda remain
        lsr a
        tax
        beq last
        clc
pairSum:
        lda (ptr1),y
        adc tmp1
        sta tmp1
        iny
        lda (ptr1),y
        adc tmp2
        sta tmp2
        iny
        dex
        bne pairSum
        jsr fold
last:   lda remain
        and #1
        beq finish
        clc
        lda (ptr1),y
        adc tmp1
        sta tmp1
        lda tmp2
        adc #0
        sta tmp2
        jsr fold
finish: ldx tmp1
        lda tmp2
        rts
fold:   bcc :+
        inc tmp1
        bne :+
        inc tmp2
        bne :+
        inc tmp1
:       rts
pages: .byte 0
remain: .byte 0
odd: .byte 0

; cc65 fastcall (dst, src, count). Copy disjoint network payloads only.
; The stack arguments are removed by popax, the C return type is void.
.importzp ptr2
.export _frameCopy
_frameCopy:
        sta remain
        stx pages
        jsr popax
        sta ptr1
        stx ptr1+1
        jsr popax
        sta ptr2
        stx ptr2+1
        ldy #0
        ldx pages
        beq tailCopy
fullCopy:
        .repeat 8
        lda (ptr1),y
        sta (ptr2),y
        iny
        .endrepeat
        bne fullCopy
        inc ptr1+1
        inc ptr2+1
        dex
        bne fullCopy
tailCopy:
        ldx remain
        beq finished
:       lda (ptr1),y
        sta (ptr2),y
        iny
        dex
        bne :-
finished:
        rts

.code
.include "lan.inc"
