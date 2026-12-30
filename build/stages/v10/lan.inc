; LANceGS banked SMSC LAN91C96. X contains the slot offset.
; $C08F selects Ethernet, bank 2 stays selected during normal traffic.
.export _lanInit,_lanSend,_lanRead
_lanInit:
        sta ioSlot
        tax
        stz $c08f,x
        stz $c08e,x
        lda #$80
        sta $c085,x
        stz $c084,x
        stz $c085,x
        ldy #0
:       jsr delay
        iny
        bne :-
        lda #$81
        sta $c080,x
        lda #3
        sta $c085,x
        lda #1
        sta $c08e,x
        lda $c081,x
        ora #$10
        sta $c081,x
        lda #9
        sta $c08d,x
        ldy #0
:       lda $6558,y
        sta $c084,x
        inx
        iny
        cpy #6
        bne :-
        ldx ioSlot
        lda #2
        sta $c08e,x
        stz $c08d,x
        lda #$40
        sta $c080,x
        txa
        clc
        adc #$88
        jsr _bindCrystal
        dec highIn+1
        dec highOut+1
        lda #1
        ldx #0
delay:  rts
; Wait for MMU idle, bounded in case the card disappears.
idle:   ldy #0
:       lda $c080,x
        lsr
        bcc delay
        dey
        bne :-
        sec
        rts
_lanSend:
        sta size
        stx size+1
        ldx ioSlot
        jsr idle
        bcs failed
        clc
        lda size
        adc #6
        and #$fe
        sta total
        lda size+1
        adc #0
        sta total+1
        ora #$20
        sta $c080,x
        ldy #0
:       lda $c08c,x
        and #8
        bne allocated
        dey
        bne :-
failed: lda #0
        tax
        rts
allocated:
        lda $c083,x
        bmi failed
        sta $c082,x
        stz $c086,x
        lda #$40
        sta $c087,x
        stz $c088,x
        stz $c088,x
        lda total
        sta $c088,x
        lda total+1
        sta $c088,x
        lda size
        ldx size+1
        jsr _csWrite
        ldx ioSlot
        lda size
        lsr
        lda #$20
        bcs :+
        stz $c088,x
        lda #0
:       sta $c088,x
        jsr idle
        bcs failed
        lda #$c0
        sta $c080,x
        lda #1
        ldx #0
        rts
_lanRead:
        ldx ioSlot
        lda $c08c,x
        and #1
        beq failed
        stz $c086,x
        lda #$e0
        sta $c087,x
        lda $c088,x
        lda $c088,x
        sta status
        and #$ac
        bne drop
        lda status
        and #$10
        cmp #$10
        lda $c088,x
        sbc #5
        sta size
        lda $c088,x
        sbc #0
        sta size+1
        cmp #6
        bcs drop
        cmp #5
        bne :+
        lda size
        cmp #241
        bcs drop
:       lda size+1
        bne :+
        lda size
        cmp #14
        bcc drop
:       lda size
        ldx size+1
        jsr _csRead
        bra release
drop:   stz size
        stz size+1
release:
        ldx ioSlot
        jsr idle
        bcs empty
        lda #$80
        sta $c080,x
        lda size
        ldx size+1
        rts
empty:  lda #0
        tax
        rts
.bss
ioSlot: .res 1
size:   .res 2
total:  .res 2
status: .res 1
