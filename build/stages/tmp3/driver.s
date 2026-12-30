; Disk entry is called with IRQs masked and the caller's P on the stack.
; These three regions belonged to startup, zerobss and the boot stub.
.setcpu "65C02"
.org $1000
 cmp #$7f
 beq tmpfs
 jmp regular
tmpfs:
 ldy $eff6
 lda $46
loop:
 ldx $47
 bne subtract
 cmp #94
 bcc mapped
subtract:
 sec
 sbc #94
 bcs :+
 dec $47
: iny
 bra loop
mapped:
 jmp setup
.res $1023-*,0
.org $6397
setup:
 asl
 inc
 inc
 ldx $42
 stx $74
 dex
 beq read
 ldx #2
read:
 stz $70
 stz $72
 sta $71,x
 txa
 eor #2
 tax
 lda $45
 sta $71,x
 jmp copy

regular: ora $0883
 jmp $47f1
.res $63ba-*,0
.org $0887
copy:
 cpy $0886
 bcs bad
 lda $66d0,y
 jsr $4964
 lda #0
error:
 ldx #0
 plp
 rts
bad: lda #$27
 bra error
.res $08a0-*,0
