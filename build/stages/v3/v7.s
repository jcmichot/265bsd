; 0.27.39 hybrid kernel only. Absolute addresses are protected by a full
; disk hash in build.py. Preserve public entries and X80-20 DMA fixups.
.setcpu "65C02"
depth=$6642
second=$6639
temp=$f921
countHi=$6656
early=$665c
fresh=$6657
block=$f933
cached=$f8e3
slot=$6653
put=$6650
left=$6646
done=$6651
data=$6648
tags=$d8eb

.segment "DMA"
.org $12ac
; ldaxysp ended with LDA low, hence Z means page aligned.
        bne bounce
        cpx #$69
        beq direct
        cpx #$80
        bcc bounce
        cpx #$bf
        bcc direct
bounce = $12ba
direct = $12cd

.segment "CHOOSE"
.org $3eee
        jsr choose
        bra $3f17
choose: lda depth
        ora second
        ora temp
        bne normal
        lda $663f
        cmp #$ee
        bne normal
        lda $6640
        cmp #$f8
        bne normal
        lda countHi
        lsr
        jmp $4593
normal: jmp $4591

.segment "ALLOC"
.org $45a9
; Reserve only after superblock persistence. Initialize a new full data
; sector with its final bytes BEFORE installing the direct/indirect link.
        lda early
        bne first
        jsr $44a8
        jsr $542c
        tax
        beq $45be

.segment "COPY"
.org $424d
; Partial sectors, secondary volumes and temporary files use this path.
        ldy #0
        ldx countHi
        beq tail
pages:  lda ($88),y
        sta ($8a),y
        iny
        bne pages
        inc $89
        inc $8b
        dex
        bne pages
tail:   cpy $6655
        beq copied
        lda ($88),y
        sta ($8a),y
        iny
        bra tail
copied: rts

; Keep the cached indirect parent unless the sector itself is replaced.
; Evict its AUX line before any write, even on failure. Metadata keeps
; the stock verified write-through path and the RAMWorks slot policy.
write:  lda block
        cmp cached
        bne evict
        stz cached
        stz cached+1
evict:  eor block+1
        jsr $4f80
        asl
        tax
        stz tags,x
        stz tags+1,x
        lda #2
        jsr $5ff8
        jsr $41fc
        lda data
        ldx data+1
        jmp $1287

setblock:
        ldx #1
:       lda fresh,x
        sta block,x
        dex
        bpl :-
        jmp write
.segment "LOOP"
.org $437c
next:   lda left
        ora left+1
        beq stop
        stz early
        jsr $411a
        beq stop
        jsr $416a
        beq stop
        jsr $41c6
        beq stop
        lda slot
        ora slot+1
        beq disk
        lda put
        beq fetch
        lda countHi
        cmp #2
        beq copy
fetch:  lda #1
        jsr $4205
copy:   jsr $4222
        lda put
        beq advance
        lda slot
        ora slot+1
        beq sync
        lda #2
        jsr $4205
advance:jsr $42c2
        bra next
stop:   bra finish
disk:   lda second
        bne read
        lda countHi
        cmp #2
        bne read
        lda put
        beq stream
        lda early
        bne advance
        jsr write
        bra check
stream: lda left+1
        cmp #4
        bcs fast
        lda $f6db
        ora $f6dd
        beq read
fast:   jsr $4211
        bra check
read:   lda block
        ldx block+1
        jsr $5380
        tax
        bne copy
        bra finish
sync:   jsr $542c
check:  tax
        bne advance
finish: lda put
        beq result
        lda done
        ora done+1
        beq result
        jsr $42ef
        tax
        beq fail
result: lda done
        ldx done+1
        rts
fail:   jmp $3f9b

.segment "INDIRECT"
.org $45c1
        jsr $44e1
        beq invalid
        lda $6659
        ora $665a
        bne linked
        lda $665b
        beq invalid
        jsr choose
        sta $6659
        stx $665a
        ora $665a
        beq invalid
        jsr $451a
        tax
        beq invalid
linked: lda $6659
        ldx $665a
        rts
invalid = $45be
first:  jsr setblock
        tax
        beq invalid
        jmp $45b7
