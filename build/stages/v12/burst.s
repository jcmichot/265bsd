; Scratch pointers are dead across a normal C call.
direction=$8c
left=$8d
page=$8f
start=$91
; W5100 2 KiB ring transfer for the 0.27.39 X80 network overlays.
; The absolute DATA operand avoids a dummy read on indexed stores.
; Y tracks the low W5100 address. ptr1 is biased by that initial byte,
; so each page boundary needs only INC ptr1+1. Split at page boundaries
; and advance the ring manually when A10..A8 roll over.
.setcpu "65C02"
.segment "CODE"
.import popax, _counters, _dataread, _setlow, _sethigh
.importzp ptr1
.export _rxBurst, _txBurst

_rxBurst:
        ldy #20                  ; Metrics.netRx
        bra begin
_txBurst:
        ldy #24                  ; Metrics.netTx
begin:  sta left
        stx left+1
        sty direction
        clc
        adc _counters,y
        sta _counters,y
        txa
        adc _counters+1,y
        sta _counters+1,y
        bcc counted
        lda _counters+2,y
        adc #0
        sta _counters+2,y
        lda _counters+3,y
        adc #0
        sta _counters+3,y
counted:
        jsr popax
        sta ptr1
        stx ptr1+1
        jsr popax
        sta start
        stx page
        jsr _setlow
        txa
        jsr _sethigh
        lda _dataread+1
        sta get+1
        sta put+1

        ; CPU pointer is now relative to the beginning of a chip page.
        sec
        lda ptr1
        sbc start
        sta ptr1
        bcs aligned
        dec ptr1+1
aligned:
        ; End is exclusive. A zero low byte finishes on page rollover.
        clc
        lda left
        adc start
        sta left
        bcc ready
        inc left+1
ready:  ldy start
next:   ldx #0
        lda left+1
        bne full
        ldx left
        beq done
full:   lda direction
        cmp #20
        bne send
        stx rend+1
        cpy #0
        bne get
        cpx #0
        bne get
        ; Full RX pages. X selects DATA without a dummy device read.
        ldx _dataread+1
unrolled:
        .repeat 4
        lda $c000,x
        sta (ptr1),y
        iny
        .endrepeat
        bne unrolled
        ldx #0
        bra advance
get:    lda $c000
        sta (ptr1),y
        iny
rend:   cpy #0
        bne get
        bra advance
send:   stx wend+1
write:  lda (ptr1),y
put:    sta $c000
        iny
wend:   cpy #0
        bne write
advance:
        cpx #0
        bne done
        dec left+1
        inc ptr1+1
        inc page
        lda page
        and #7
        bne next
        lda page
        sec
        sbc #8
        sta page
        jsr _sethigh
        lda #0
        jsr _setlow
        bra next
done:   rts
