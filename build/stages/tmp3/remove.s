; Preserve removeLocal's cc65 frame. Protect the root of the memory volume
; like a sticky directory: only the file owner or root can unlink there.
.setcpu "65C02"
.org $374d
 ldy #$86
 jsr $5bbf
 cpx #0
 bne high
 cmp #3
 bcc fail
high:
 ldy $f6e2
 bne leaf
 cpx #0
 bne dev
 cmp #12
 beq fail
 cmp #19
 beq fail
dev:
 cpx $02b1
 bne leaf
 cmp $02b0
 beq fail
leaf:
 lda $f939
 cmp #'.'
 bne fetch
 lda $f93a
 beq fail
 cmp #'.'
 bne fetch
 lda $f93b
 beq fail
fetch:
 ldy #$88
 jsr $3bdf
 beq fail
 lda $6639
 cmp #127
 bne ok
 lda $f949
 eor #2
 ora $f94a
 bne ok
 jsr $56c2
 cpx #0
 bne check
 cmp #0
 beq ok
check:
 ldy #$44
 cmp ($80),y
 bne fail
 iny
 txa
 cmp ($80),y
 beq ok
fail:
 ldx #0
 txa
 jmp $38aa
ok:
 ; Match directory bit against removeLocal's boolean argument.
 ldy #$41
 lda ($80),y
 asl
 asl
 lda #0
 rol
 ldy #$84
 cmp ($80),y
 bne fail
.res $37ce-*,$ea
