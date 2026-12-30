; MAIN entry points installed after RAMWorks detection.
.setcpu "65C02"
.org $1000
 cmp #127
 beq :+
 ora $0883
 jmp $47f1
: lda #3
enter:
 ldx #$ff
 stx $c073
 stz $c003
.assert *=$1014,error,"AUX entry"
secondary:
 beq original
 ldx $02c7
 cpx #127
 beq inode
original:
 jmp $3ff8
inode:
 jmp invoke              ; A=0 from the native inode read
.res $1023-*,0
.org $6397
 lda $6639
 cmp #127
 bne remaining
 jsr invoke              ; A=127, regular transfer
remaining:
 lda $6646
 ora $6647
 rts
invoke:
 php
 sei
 jmp enter
.assert *=$63ad,error,"superblock gate"
 ldy $02c7
 cpy #127
 bne disk
 tay                     ; return with Z clear on success
 bra invoke
disk:
 jmp $3c25
.res $63ba-*,0
.org $887
 jsr $2385
 lda $6639
 cmp #127
 beq done
 lda ($80)
done: rts
.assert *=$894,error,"inode"
 ldx $6639
 jmp secondary
.assert *=$89a,error,"return"
 stz $c073
 nop
 plp
 rts
