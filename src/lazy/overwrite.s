; READLINE printable-key handler for the pinned kernel image.
; Frame entries at 7, 8 and 9 are cursor, character and line length.
; The previous cursor glyph was already restored by the input loop.
.setcpu "65C02"
.org $979c
line = $edc0
        ldy #7
        lda ($80),y
        tax
        ldy #9
        cmp ($80),y
        bcc replace
        cmp #155
        bcs resume
        inc a
        sta ($80),y
        stz line+1,x
replace:
        dey
        lda ($80),y
        sta line,x
        inx
        txa
        dey
        sta ($80),y
        iny
        lda ($80),y
        jsr $1023
resume: jmp $9399
.res $9833-*, $ea
