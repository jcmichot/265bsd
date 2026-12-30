; The original guard is called by exec too. Only the open adapter enters
; at $6b04 with a choice of pathname buffer. Never touch saved ZP at $9f40.
.setcpu "65C02"
.org $6b00
        ldx #$10
        bra check
open:   stx $ba6d       ; low address loaded by PROC for the lookup
check:  lda $9f00,x
        beq valid
        inx
        beq bad
        cpx #$40
        bne check
bad:    lda #0
        tax
        rts
valid:  ldx #0
        inc a
        rts
.assert * <= $6b1e, error, "path guard overflow"
