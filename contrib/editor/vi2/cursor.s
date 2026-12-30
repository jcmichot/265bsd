; High bit of the row number requests one cursor cell on Apple //e.
; ROW[0] selects an even AUX or odd MAIN column. ROW[1] is the glyph.
patch:
        and #$7f
        asl
        tax
        lda rows,x
        sta ptr1
        lda rows+1,x
        sta ptr1+1
        php
        sei
        stz $c001
        lda line
        lsr
        tay
        bcs :+
        stz $c055
:       lda line+1
        sta (ptr1),y
        stz $c054
        stz $c000
        plp
        rts
