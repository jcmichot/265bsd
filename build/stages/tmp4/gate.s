; Main memory gates, installed only on a machine with a V7 RAM mount.
.setcpu "65C02"
.org $1000
 cmp #127
 beq :+
 ora $0883
 jmp $47f1
: lda #0             ; block operation, caller already saved P
enter:
 ldx #$ff ; patched at mount to the physical bank containing the driver
 stx $c073
 stz $c003
.assert *=$1014,error,"auxiliary entry"
secondary:
 ldx $02c7
 cpx #127
 beq :+
 jmp $3ff8
: txa
 php
 sei
 bra enter
.res $1023-*,0
.org $6397
; At 437c V7 already checked permissions, offset, EOF and free space.
 lda $6639
 cmp #127
 bne remaining
 jsr invoke
remaining:
 lda $6646
 ora $6647
 rts
invoke:
 php
 sei
 lda #1
 jmp enter
.assert *=$63af,error,"inode gate"
 ldx $6639
 beq :+
 jmp secondary
: jmp $3ff8
.res $63ba-*,0
.org $887
; Skip only the RAM unit's redundant disk verification.
 jsr $2385
 lda $6639
 cmp #127
 beq skip
 lda ($80)
 rts
skip: lda #1
 rts
.res $899-*,0
 stz $c073
 ldx #0
 plp
 rts
