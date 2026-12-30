; Mirrored bridge code. RAMRD can change while the instructions execute.
; Input $70/$71 points to a page. X is preserved. A is zero iff all 256
; bytes are zero. Test in groups to leave a dense page early.
pageUsed:
        ldy #0
        lda #0
        stz $c003
:       .repeat 16
        ora ($70),y
        iny
        .endrepeat
        cmp #0
        bne :+
        cpy #0
        bne :-
:       stz $c002
        rts

; Select RAMWRT only after patching the absolute page addresses
; in MAIN. Each loop covers sixteen columns of the destination page.
clearPage:
        lda $71
.repeat 16,i
        sta zeroLoop+2+i*3
.endrepeat
        stz $c005
        lda #0
        ldy #15
zeroLoop:
.repeat 16,i
        sta $0800+i*16,y
.endrepeat
        dey
        bpl zeroLoop
        stz $c004
        rts

; RAMWorks fork. Reads and writes share the same bank selector, so
; initialized pages still travel through MAIN. Avoid both copies for
; a zero page. Unrolled stores use absolute indexing in the child.
clonePage:
        lda selector
        sta $c073
        stz $70
        lda $73
        sta $71
        jsr pageUsed
        bne initialized
        lda child
        sta $c073
        jmp clearPage
initialized:
        jsr readPage
        lda $73
.repeat 16,i
        sta cloneLoop+5+i*6
.endrepeat
        lda child
        sta $c073
        stz $c005
        ldy #15
cloneLoop:
.repeat 16,i
        lda $9000+i*16,y
        sta $0800+i*16,y
.endrepeat
        dey
        bpl cloneLoop
        stz $c004
        rts
