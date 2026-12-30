; Save physical count in the boot loader's expired sector counter.
.setcpu "65C02"
.org $887
 jsr $8474
 sta $0886
 cmp #7
 bcc done
 beq small
 cmp #32
 bcs large
 lda #8
 rts
small:
 lda #4
 rts
large:
 sbc #23
done: rts
