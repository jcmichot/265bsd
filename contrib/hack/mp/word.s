; Immutable Hack tables use the same lazy page directory as code.
; Page bases are generated from the final packed layout, including the
; reserved bridge region. Only a cold page needs a supervisor call.
.export _mp_word
.import direct_word
.segment "CODE"
.export table_word
.segment "BSS"
; ALTZP is off during lookup. Use spare direct-page bytes instead
; of BSS in the kernel language card. Do not touch the window tag.
savedBank = $9cfa
savedAddr = $9cfd
.segment "CODE"
_mp_word:
        ; The parser follows the callback pages (1024 words per page).
        pha
        txa
        clc
        adc #CALLBACK_PAGES*4
        tax
        pla
.proc table_word
        stz $c008
        asl
        sta $54
        txa
        rol
        pha
        lsr
        lsr
        lsr
        tay
        pla
        and #7
        ora bases,y
        sta $55
        lda $9c9f
        sta savedBank
        tya
        clc
        adc #<FIRST_TABLE
        ldx #>FIRST_TABLE
        bcc lookup
        inx
lookup: jsr $9b12
        ldy $9c9f
        bne ready
        sta $9f04
        stx $9f05
        lda $54
        sta savedAddr
        lda $55
        sta savedAddr+1
        stz $c009
        brk
        .byte 81
        cmp #0
        bne fault
        stz $c008
        lda savedAddr
        sta $54
        lda savedAddr+1
        sta $55
        lda $9f04
        ldx $9f05
        jsr $9b12
ready:  lda $9c9f
        ldx $4f
        ldy #1
        jsr direct_word
        ldy savedBank
        sty $9c9f
        stz $c009
        rts
fault:  lda #126
        sta $9f04
        brk
        .byte 60
bases:  .repeat ::TABLE_COUNT,i
        slotnum .set (::FIRST_TABLE+i) .mod 22
        .byte 8*(slotnum+1+(slotnum>=18))
        .endrepeat
.endproc
