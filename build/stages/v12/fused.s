; Sum TCP payload while staging bytes for the NIC. Odd tail is zero padded only in the sum.
.include "crystal.s"
.code
.export _copySum
.proc _copySum
        sta remain
        stx pages
        jsr popax
        sta ptr1
        stx ptr1+1
        jsr popax
        sta ptr2
        stx ptr2+1
        stz tmp1
        stz tmp2
        ldy #0
        ldx pages
        beq partial
        clc
pageSum:
        .repeat 4
        lda (ptr1),y
        sta (ptr2),y
        adc tmp1
        sta tmp1
        iny
        lda (ptr1),y
        sta (ptr2),y
        adc tmp2
        sta tmp2
        iny
        .endrepeat
        bne pageSum
        inc ptr1+1
        inc ptr2+1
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
        sta (ptr2),y
        adc tmp1
        sta tmp1
        iny
        lda (ptr1),y
        sta (ptr2),y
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
        sta (ptr2),y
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
.endproc
