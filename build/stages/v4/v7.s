; 0.27.39 hybrid kernel only. Absolute addresses are protected by a full
; disk hash in make.py. Preserve public entries and X80-20 DMA fixups.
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

credit=$68b6
freeLo=$f887
count=$f6e9
syncsuper=$2d15
choose=$3ef3
.segment "HOOK"
.org $45a3
        jsr batch

.segment "VERIFY"
.org $562c
; Verify both pages, including arbitrary unaligned sources. Return nonzero
; on first differing byte. The read-back buffer begins at $7600 ($6c00 in X80-20).
        sta $88
        sta $8a
        stx $89
        inx
        stx $8b
        ldy #0
        ldx #0
:       lda ($88),y
        eor $7600,y
        bne mismatch
        lda ($8a),y
        eor $7700,y
        bne mismatch
        iny
        bne :-
mismatch:rts

; V7 serializes allocation. Persist the reduced free list first. Its
; in-memory cursor stays on the next reserved entry, so each candidate
; still undergoes V7 range checks. Never cross a refill record.
batch:  lda credit
        beq plan
        dec credit
        rts
plan:   lda early
        beq single
        lda left+1
        lsr
        dec
        and #7   ; first short group, then groups of eight
        beq single
        cmp count
        bcs single
        cmp freeLo
        bcs single
        sta credit
        lda count
        pha
        sec
        sbc credit
        sta count
        lda freeLo
        pha            ; carry still set by count - credit
        sbc credit
        sta freeLo
        jsr syncsuper
        tay
        pla
        sta freeLo
        pla
        sta count
        tya
        rts
single: jmp syncsuper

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
stream: jsr $4211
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
finish: lda credit
        beq settled
        stz credit
        jsr syncsuper
        tax
        beq fail
settled:lda put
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


.segment "TAIL"
.org $424d
; Full pages first. Copy a partial tail backwards using Y as the count.
; Cache and caller are disjoint here.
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
tail:   ldy $6655
        beq copied
:       dey
        lda ($88),y
        sta ($8a),y
        tya
        bne :-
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
.segment "LINK"
.org $45ee
        jsr setblock
