; V7 directory lookup. scanDirBlock(size,base) receives the directory
; size on the cc65 stack and a 512-byte-aligned file offset in A/X.
; V7CACHE is aligned, so ptr1's low byte also indexes the current page
; in the file. ptr2+1 tracks the file page independently of the cache.
.segment "CODE"
.import _cache, _leaf, _hole, _match
.import popax
.importzp ptr1, ptr2
.export _scanDirBlock
.assert <_cache = 0, lderror, "V7 directory buffer must be page aligned"
.proc _scanDirBlock
        stx ptr2+1
        jsr popax
        sta ptr1
        txa
        sec
        sbc ptr2+1
        ldx #32
        cmp #2
        bcs full
        ; Last block: (size-base) / 16. The caller rejects torn entries.
        lsr a
        lda ptr1
        ror a
        lsr a
        lsr a
        lsr a
        tax
        beq miss
full:   stz ptr1
        lda #>_cache
        sta ptr1+1
entry:  ldy #1
        lda (ptr1)
        ora (ptr1),y
        beq empty
        iny
name:   lda (ptr1),y
        cmp _leaf-2,y
        bne next
        cmp #0
        beq found
        iny
        cpy #16
        bne name
        ; All 14 bytes match. Full-length names have no trailing zero.
found:  lda ptr1
        sta _match
        lda ptr2+1
        sta _match+1
        ldy #1
        lda (ptr1),y
        tax
        lda (ptr1)
        rts
empty:  lda _hole
        and _hole+1
        cmp #$ff
        bne next
        lda ptr1
        sta _hole
        lda ptr2+1
        sta _hole+1
next:   clc
        lda ptr1
        adc #16
        sta ptr1
        bcc advance
        inc ptr1+1
        inc ptr2+1
advance:dex
        bne entry
miss:   lda #0
        tax
        rts
.endproc

; The direct-mapped cache uses the folded bytes of the V7 block
; number. Keep $5000-$5fff free for history and slots 0..3 for a child
; shell while reserved. The caller retains the index across cache fill.
.import _bankCount, _reserved
.export _v7Slot
; Fold the upper block byte into the low byte. Streaming reads
; compute the same key from the argument on the software stack.
cachedSlot:
        eor _cached+1
.proc _v7Slot
        ; Fold bit 6 into bit 3 before masking. In particular V7 inode
        ; sector 1025 and directory sector 1089 must not evict each other.
        bit #$40
        beq :+
        eor #8
:
        ldx _bankCount
        cpx #8
        bcs wide
        cpx #6
        bcs medium
        and #31
medium: and #63
; Only AUX0 has reserved pages. Fold 24..31 onto 16..23 normally.
; X80-20 temporarily borrows slots 15..23 and folds 15..31 onto 0..7.
; RAMWorks slots 32..127 and AUX0's unaffected tags stay valid.
wide:   and #127
        ldx #0
        cmp #32
        bcs done
        .export _v7Limit, _v7Mask
_v7Limit = *+1
        cmp #24
        bcc small
_v7Mask = *+1
        and #23
small:  cmp #4
        bcs done
        ldy _reserved
        beq done
        ora #4
done:   rts
.endproc

; Serialized like the existing leaf, parent, hole and match globals.
; Separate the root from the latest nested directory. Both slots store
; a full 14-byte key, local parent, target and directory entry offset.
.import _parent, _cwd, _deviceLeaf, _search
.import _publicSearch
.export _lookup, _invalidateNames
.segment "DATA"
pathCursor: .word 0
hereDir:    .word 0
slotSize = 20
names:      .res slotSize*2,0
.segment "CODE"
_invalidateNames:
        stz names+1
        stz names
        stz names+slotSize+1
        stz names+slotSize
        rts

.proc cachedSearch
        lda hereDir
        ldx hereDir+1
        ldy _second
        bne bypass
        ldy #slotSize
        cpx #0
        bne keyed
        cmp #2
        bne keyed
        ldy #0
keyed:  phy
        cmp names,y
        bne miss
        txa
        cmp names+1,y
        bne miss
        ldx #0
check:  lda _leaf,x
        cmp names+6,y
        bne miss
        ; Both keys are zero-padded. Stop at a shared terminator.
        cmp #0
        beq hit
        iny
        inx
        cpx #14
        bne check
hit:    ply
        lda names+4,y
        sta _match
        lda names+5,y
        sta _match+1
        ldx #$ff
        stx _hole
        stx _hole+1
        lda names+3,y
        tax
        lda names+2,y
        rts
bypass: jmp _search
miss:   lda hereDir
        ldx hereDir+1
        jsr _search
        ply
        cpx #0
        bne store
        cmp #0
        beq done
store:  phy
        ldy _publicSearch
        bne :+
        ply
        rts
:       ply
        pha
        phx
        sta names+2,y
        txa
        sta names+3,y
        lda hereDir
        sta names,y
        lda hereDir+1
        sta names+1,y
        lda _match
        sta names+4,y
        lda _match+1
        sta names+5,y
        ldx #0
copy:   lda _leaf,x
        sta names+6,y
        iny
        inx
        cpx #14
        bne copy
        plx
        pla
done:   rts
.endproc

; A/X is the pathname. Resolve mounts on every hit so a changed mount
; table never becomes part of a cached result. Never cache a miss:
; create needs a fresh hole and the parent's storage class.
.proc _lookup
        sta pathCursor
        stx pathCursor+1
        sta ptr1
        stx ptr1+1
        stz _parent
        stz _parent+1
        lda (ptr1)
        cmp #'/'
        beq root
        lda _cwd
        ldx _cwd+1
        bra begin
root:   lda #2
        ldx #0
begin:  jsr _decodeVolume
next:   sta hereDir
        stx hereDir+1
        ora hereDir+1
        bne parse
        jmp absent
parse:  lda pathCursor
        sta ptr1
        lda pathCursor+1
        sta ptr1+1
skip:   lda (ptr1)
        bne :+
        jmp finish
:       cmp #'/'
        bne component
        inc ptr1
        bne skip
        inc ptr1+1
        bra skip
component:
        ldy #0
letter: lda (ptr1),y
        beq delimiter
        cmp #'/'
        beq delimiter
        cpy #14
        bcc :+
        jmp absent
:       ldx _second
        beq save
        ldx _mountedPro
        beq save
        cmp #'a'
        bcc save
        cmp #'z'+1
        bcs save
        and #$df
save:   sta _leaf,y
        iny
        bra letter
delimiter:
        pha
        tya
        clc
        adc ptr1
        sta pathCursor
        lda ptr1+1
        adc #0
        sta pathCursor+1
        lda #0
pad:    sta _leaf,y
        iny
        cpy #15
        bne pad
        lda _second
        beq local
        lda hereDir+1
        bne regular
        lda hereDir
        cmp #2
        bne regular
        lda _leaf
        cmp #'.'
        bne regular
        cmp _leaf+1
        bne regular
        lda _leaf+2
        bne regular
        stz _second
        lda _mountIno
        sta hereDir
        lda _mountIno+1
        sta hereDir+1
local:  lda hereDir
        cmp $02b0
        bne regular
        lda hereDir+1
        cmp $02b1
        bne regular
        lda _leaf
        cmp #'.'
        beq noParent
        pla
        bne absent
        jmp _deviceLeaf
noParent:
        pla
        bra walk
regular:
        pla
        bne walk
        lda hereDir+1
        ldx _second
        beq parent
        ldy $e0f0
        lda $e0d0,y
        cmp #3
        bne walk
        jsr encode
parent: sta _parent+1
        lda hereDir
        sta _parent
walk:   jsr cachedSearch
        ldy _second
        bne again
        cpx #0
        bne enter
        cmp #0
        beq absent
enter:  jsr _enterVolume
        ldy _second
        beq again
        stz _parent
        stz _parent+1
again:  jmp next
finish: ldx hereDir+1
        lda _second
        beq result
        cpx #4
        bcs absent
        jsr encode
        tax
result: lda hereDir
        stz _second
        rts
absent: stz _second
        lda #0
        tax
        rts
encode: lda $e0f0
        asl
        asl
        ora #$40
        ora hereDir+1
        rts
.endproc
