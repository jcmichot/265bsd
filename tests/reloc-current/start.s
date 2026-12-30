.setcpu "65C02"
.importzp sp
.import _check
.segment "STARTUP"
startCode:
        stz sp
        lda #$9b
        sta sp+1
        jsr _check
        beq fail
        ; Force HIGH relocation to carry when the base ends in $07.
        lda #<message
        sta $48
        lda #>message
        sta $49
        ldy #0
:       lda ($48),y
        sta $9f80,y
        iny
        cpy #9
        bne :-
        lda #1
        sta $9f04
        sty $9f05
        brk
        .byte 4
        lda #0
        bra quit
fail:   lda #1
quit:   sta $9f04
        brk
        .byte 60
.res $fd-(*-quit)- (quit - startCode),0
message: .byte "RELOC OK",10
