; Adapter les opérandes absolus des huit accès à la carte.
; Un accès indexé peut lire le port DATA deux fois et avancer son pointeur.
.setcpu "65C02"
.segment "CODE"
.export _bindslot
_bindslot:
        asl
        asl
        asl
        asl
        ora #$84
        sta _mode+1
        sta _setmode+1
        inc
        sta _high+1
        sta _sethigh+1
        inc
        sta _low+1
        sta _setlow+1
        inc
        sta _dataread+1
        sta _datawrite+1
        rts

.macro port reader,writer
.export reader,writer
reader: lda $c000
        ldx #0
        rts
writer: sta $c000
        rts
.endmacro
port _mode,_setmode
port _high,_sethigh
port _low,_setlow
port _dataread,_datawrite

; WIP3. Shared 65C02 code in the gap after the network descriptor.
; Arguments: absolute W5100 ring address, CPU buffer, nonzero length.
; The card increments DATA automatically, but does not wrap at 2 KiB.
; Use absolute accesses to DATA so that no indexed dummy read advances it.
.segment "BURST"
.import popax, _counters
.importzp ptr1
.export _rxBurst, _txBurst
_rxBurst:
        ldy #20                 ; offsetof(Metrics, netRx)
        bra begin
_txBurst:
        ldy #24                 ; offsetof(Metrics, netTx)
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
        lda left
        beq aligned
        inc left+1
aligned:
        jsr popax
        sta ptr1
        stx ptr1+1
        jsr popax
        pha
        stx page
        txa
        jsr _sethigh
        pla
        pha
        jsr _setlow
        pla
        tax
        lda _dataread+1         ; absolute port patched by bindslot()
        sta get+1
        sta put+1
        ldy #0
loop:   lda direction
        cmp #20
        bne write
get:    lda $c000
        sta (ptr1),y
        bra advance
write:  lda (ptr1),y
put:    sta $c000
advance:
        dec left
        bne more
        dec left+1
        beq done
more:   iny
        bne next
        inc ptr1+1
next:   inx
        bne loop
        inc page
        lda page
        and #7
        bne loop
        lda page
        sec
        sbc #8
        sta page
        jsr _sethigh
        lda #0
        jsr _setlow
        bra loop
done:   rts
direction: .byte 0
left:   .word 0
page:   .byte 0
