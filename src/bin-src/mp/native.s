; Main-data ABI. RAMWRT and ALTZP stay on main memory. Only the
; instruction stream changes. Gate bytes live in process-private ZP.
.export bank_enter,bank_a,bank_pc,_bank_selector
.segment "BSS"
bank_a: .res 1
bank_pc:.res 2
_bank_selector: .res 1
.segment "CODE"
gate:
        stz $c002
        jmp operation
        stz $c002
        rts
        stz $c003
        jmp ($5d)
        stz $c003
        lda ($5d),y
        stz $c002
        rts
        stz $c003
        rts
gate_end:
.assert gate_end-gate = 29, error, "bank switch gate layout changed"
bank_enter:
        php
        sei
        phx
        ; Copy the switch instructions to ZP so that the next opcode
        ; remains visible across a RAMRD transition.
        ldx #gate_end-gate-1
:       lda gate,x
        sta $40,x
        dex
        bpl :-
        plx
.ifdef SCHEDULED
        lda _bank_selector
        bne :+
        ; No private auxiliary frame. Use the same code in main RAM.
        lda #2
        sta $4b
        sta $51
        sta $5a
:
.endif
        lda bank_pc
        sta $5d
        lda bank_pc+1
        sta $5e
        lda bank_a
        jsr enter
        stz $c073
        plp
        rts
enter:  jsr choose
        jmp $4a
choose: pha
        lda _bank_selector
        sta $c073
        pla
        rts
operation:
        sta bank_a
        php
        pla
        sta $5f
        pla
        sta $5d
        pla
        sta $5e
        phy
        ldy #3
:       jsr $50
        sta execute-1,y
        dey
        bne :-
        ply
        stz $c073
        lda execute
        cmp #$4c
        beq tail
        lda $5d
        clc
        adc #3
        sta bank_pc
        lda $5e
        adc #0
        pha
        lda bank_pc
        pha
tail:   lda $5f
        pha
        lda bank_a
        plp
execute:.res 3,$ea
        ; Nested calls may have changed both the inline instruction
        ; and the active bank. The calling PC survives on the stack.
        php
        jsr choose
        plp
        jmp $59          ; switch reads back to AUX and return
