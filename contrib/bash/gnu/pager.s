; Fastcall word index in AX. A 64-byte cache avoids remapping code
; on every sequential access. The caller's MP1 bank must be restored
; before returning, even when the caller itself runs at $9000.
.export _mp_word
.import parser_base, mp_current
.segment "DATA"
tag:    .word $ffff
.segment "BSS"
cache:  .res 64
offset: .res 1
page:   .res 2
.segment "CODE"
.proc _mp_word
        asl
        sta page
        and #63
        sta offset
        txa
        rol
        sta page+1
        lda page
        and #$c0
        sta page
        cmp tag
        bne miss
        lda page+1
        cmp tag+1
        beq hit
miss:   lda page+1
        lsr
        lsr
        lsr
        clc
        adc #<parser_base
        ldx #>parser_base
        bcc load
        inx
load:   jsr map
        lda page+1
        and #7
        ora #$90
        sta fetch+2
        lda page
        sta fetch+1
        ldx #63
fetch:  lda $9000,x
        sta cache,x
        dex
        bpl fetch
        lda mp_current
        ldx mp_current+1
        cpx #$ff
        beq commit
        jsr map
commit: lda page
        sta tag
        lda page+1
        sta tag+1
hit:    ldy offset
        ldx cache+1,y
        lda cache,y
        rts
map:    sta $9f04
        stx $9f05
        brk
        .byte 81
        cmp #0
        beq ok
        lda #126
        sta $9f04
        brk
        .byte 60
ok:     rts
.endproc
