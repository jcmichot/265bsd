; Root V7 block lookup. Keep the existing secondary-volume path, counters
; and AUX mapping rules. All calls are synchronous, as for the C buffer.
.segment "CODE"
.import _cached, _end, _last, _hits, _misses, _noCache, _readSecondary
.export _readblk, _syncblk, _inodeAddress
.import _writing
.proc _readblk
        cpx #0
        bne valid
        tay
        bne valid
        rts
valid:  ldy _second
        beq root
        jmp _readSecondary
root:   cmp _cached
        bne check
        cpx _cached+1
        beq ok
check:  ; Reject out-of-range requests before changing the cached key.
        cmp _end
        pha
        txa
        sbc _end+1
        pla
        bcs clear
        sta _cached
        stx _cached+1
        ldy _noCache
        bne disk
        jsr cachedSlot
        asl
        tax
        lda _tags,x
        cmp _cached
        bne miss
        lda _tags+1,x
        cmp _cached+1
        bne miss
        inc _hits
        bne :+
        inc _hits+1
:       txa
        lsr
        tay
        lda #1
        jsr line
ok:     ldx #0
        lda #1
        rts
miss:   inc _misses
        bne disk
        inc _misses+1
disk:   lda #1
        jsr sectorIO
        bra checked
sectorIO:
        jsr pusha
        lda _cached
        ldx _cached+1
        jsr pushax
        lda #<_cache
        ldx #>_cache
        jmp _io
checked:tax
        beq clear
        lda _noCache
        bne ok
        lda _cached
        jsr cachedSlot
        asl
        tax
publish:txa
        lsr
        tay
        lda _cached
        sta _tags,x
        lda _cached+1
        sta _tags+1,x
        lda #2
        jsr line
        bra ok
clear:  stz _cached
        stz _cached+1
fail:   ldx #0
        txa
        rts
.endproc

; A write invalidates the slot first. Only the verified root sector
; may be republished. Secondary transactions have their own superblock.
.proc _syncblk
        lda _cached
        ora _cached+1
        beq bad
        lda _writing
        bne other
        lda _cached
        jsr cachedSlot
        asl
        tax
        stz _tags,x
        stz _tags+1,x
        ; Preserve the invalidated slot while the disk layer writes and
        ; verifies this sector. A failed transfer must never publish a tag.
        phx
        lda #2
        jsr _readblk::sectorIO
        plx
        cmp #0
        beq _readblk::clear
        lda _noCache
        beq _readblk::publish
        jmp _readblk::ok
other:  lda #2
        jmp _readblk::sectorIO
bad:    tax
        rts
.endproc

; A=operation, Y=slot. Share the standard transfer accounting and the
; special Applesoft mapping implemented by _auxblock.
line:   stz ptr2
        ldx #>_cache
        stx ptr2+1
target: phy
        jsr pusha
        pla
        pha
        cmp #32
        bcc zero
        lsr
        lsr
        lsr
        lsr
        lsr
        tax
        lda _bankmap+4,x
        bra bank
zero:   lda #0
bank:   jsr pusha
        pla
        and #31
        asl
        clc
        adc #$20
        jsr pusha
        lda ptr2
        ldx ptr2+1
        jmp _auxblock

; Return the address of the 64-byte inode in the aligned V7 buffer.
; Both the validity bound and the data source follow the current volume.
.proc _inodeAddress
        cmp #1
        bcs :+
        dex
:       dec a
        cmp _last
        pha
        txa
        sbc _last+1
        pla
        bcs invalid
        pha
        stx ptr1
        .repeat 3
        lsr ptr1
        ror
        .endrepeat
        clc
        adc #2
        ldx ptr1
        bcc :+
        inx
:       jsr _readblk
        tax
        pla
        cpx #0
        beq invalid
        ldx #>_cache
        bit #4
        beq :+
        inx
:       ror
        ror
        ror
        and #$c0
        rts
invalid:ldx #0
        txa
        rts
.endproc

; Byte position of the low word in a packed PDP-11 disk address.
; Direct slots 0..9, then single, double and triple indirection.
.export _addressOffset
.proc _addressOffset
        cpx #0
        bne high
        cmp #10
        bcs single
        sta ptr1
        asl
        adc ptr1
        adc #13
        rts
single: cmp #138
        bcs double
        lda #43
        rts
high:   cmp #$8a
        txa
        sbc #$40          ; 16522 = $408a
        ldx #0
        bcc double
        lda #49
        rts
double: lda #46
        rts
.endproc

; Return a mixed-word-order V7 size in cc65's sreg:AX.
.importzp sreg
.export _length32
.proc _length32
        sta ptr1
        stx ptr1+1
        ldy #8
        lda (ptr1),y
        sta sreg
        iny
        lda (ptr1),y
        sta sreg+1
        ldy #11
        lda (ptr1),y
        tax
        dey
        lda (ptr1),y
        rts
.endproc

; Sequential full-sector reads already have a validated root block.
; Deliver an AUX hit directly to the caller. A miss takes the original
; streaming I/O path without evicting either data or indirect metadata.
.export _streamRead
.proc _streamRead
        sta ptr2
        stx ptr2+1
        lda _noCache
        bne disk
        ldy #1
        lda (sp),y
        eor (sp)
        jsr _v7Slot
        asl
        tax
        lda (sp)
        cmp _tags,x
        bne disk
        ldy #1
        lda (sp),y
        cmp _tags+1,x
        bne disk
        inc _hits
        bne :+
        inc _hits+1
:       txa
        lsr
        pha
        jsr incsp3
        ply
        lda #1
        jsr target
        jmp _readblk::ok
disk:   lda ptr2
        ldx ptr2+1
        jmp _io
.endproc

; Scan a sector backwards, then initialize the free record in place.
; The stack holds the kind, inode high byte and inode low byte.
; No pointer into the buffer survives an I/O request.
.import _hotIno, _parentKind, _fileMode, _fsStage
.import _nextFree, decax1
.export _allocateRecord
.proc _allocateRecord
        pha
        lda _writing
        bne mounted
        lda _nextFree
        ldx _nextFree+1
        bra sector
mounted:lda _last
        ldx _last+1
sector: phx
        pha
        jsr _inodeAddress
        cpx #0
        beq failed
        sta ptr1
        stx ptr1+1
probe:  ldy #1
        lda (ptr1),y
        ora (ptr1)
        beq found
        ; The sector holds eight records. Reuse its buffer until
        ; the previous inode lies in a different sector.
        pla
        plx
        cmp #1
        bcs :+
        dex
:       dec a
        cpx #0
        bne :+
        cmp #3
        bcc none
:       bit #7
        beq sector
        phx
        pha
        sec
        lda ptr1
        sbc #64
        sta ptr1
        bcs probe
        dec ptr1+1
        bra probe
failed: pla
        pla
none:   pla
        ldx #0
        txa
        rts
found:  stz _hotIno
        stz _hotIno+1
        ldy #63
        lda #0
clear:  sta (ptr1),y
        dey
        bne clear
        lda _writing
        bne kind
        lda _parentKind
        ldy #51
        sta (ptr1),y
kind:   jsr setOwner
        tsx
        lda $0103,x
        beq file
        cmp #2
        beq fifo
        lda #$ed
        ldx #$41
        ldy #2
        bra init
fifo:   lda #$a4
        ldx #$11
        bra single
file:   lda _fileMode
        ldx _fileMode+1
single: ldy #1
init:   sta (ptr1)
        tya
        ldy #2
        sta (ptr1),y
        dey
        txa
        sta (ptr1),y
        lda #4
        sta _fsStage
        lda ptr1
        ldx ptr1+1
        jsr _stamp
        jsr _syncblk
        beq failed
        pla
        plx
        ply
        ldy _writing
        bne done
        ; Publish a candidate only after verified completion. The next
        ; allocation still checks the mode before touching the record.
        pha
        phx
        jsr decax1
        sta _nextFree
        stx _nextFree+1
        plx
        pla
done:   rts
.endproc

; Read the requested little-endian word without an intermediate inode.
; The only offsets used by V7 are 0 (mode) and 50 (storage class).
.export _attr, _fsize
.proc _attr
        pha
        jsr popax
        jsr _inodeAddress
        ply
        cpx #0
        beq done
        sta ptr1
        stx ptr1+1
        iny
        lda (ptr1),y
        tax
        dey
        lda (ptr1),y
done:   rts
.endproc

.segment "FD"
.import sizeAddress11
.proc _fsize
        jsr sizeAddress11
        cpx #0
        beq :+
        jmp _length32
:
        stz sreg
        stz sreg+1
        rts
.endproc

.segment "CODE"

; Compare the full readback of each verified metadata or data write.
; DMA is always page-aligned, even under the X80-20 mapping.
.import __DMA_START__
.export _differs512
.proc _differs512
        ; The aligned V7 buffer permits direct absolute comparisons.
        ; Compare both halves before accepting a write, including byte 511.
        cmp #<_cache
        bne generic
        cpx #>_cache
        bne generic
        ldx #0
        ldy #0
; Two offsets per iteration, with the full 512 bytes verified.
:       .repeat 2
        lda _cache,y
        eor __DMA_START__,y
        bne mismatch
        lda _cache+256,y
        eor __DMA_START__+256,y
        bne mismatch
        iny
        .endrepeat
        bne :-
mismatch:
        rts
generic:
        sta ptr1
        stx ptr1+1
        ldy #0
        ldx #0
        ; A single DMA relocation keeps the X80 reverse table within 60 bytes.
        stz ptr2
        lda #>__DMA_START__
        sta ptr2+1
        ldx #2
pages:  .repeat 4
        lda (ptr1),y
        eor (ptr2),y
        bne different
        iny
        .endrepeat
        bne pages
        inc ptr1+1
        inc ptr2+1
        dex
        bne pages
different:
        ldx #0
done:
        rts
.endproc

; Both a task Owner and a console Identity start with the effective
; uid/gid pair. The console owns the four supplementary groups.
.import _caller, _suDepth, _identities
.importzp tmp1, tmp2
.export _userID, _allowed
.proc consoleID
        ldy _suDepth
        lda lo,y
        sta ptr2
        lda hi,y
        sta ptr2+1
        rts
lo:     .repeat 9,i
        .byte <(_identities+44*i)
        .endrepeat
hi:     .repeat 9,i
        .byte >(_identities+44*i)
        .endrepeat
.endproc
.proc credential
        lda _caller+1
        beq consoleID
        sta ptr2+1
        lda _caller
        sta ptr2
        rts
.endproc
_userID:
        jsr credential
        ldy #1
        lda (ptr2),y
        tax
        lda (ptr2)
        rts

; ptr1 is the new inode. Ownership must precede its verified write.
.proc setOwner
        jsr credential
        ldy #3
copy:   lda (ptr2),y
        phy
        iny
        iny
        iny
        iny
        sta (ptr1),y
        ply
        dey
        bpl copy
        rts
.endproc

; Fastcall bit mask in A, inode on cc65 stack. Use both ID bytes.
.proc _allowed
        sta tmp1
        jsr popax
        sta ptr1
        stx ptr1+1
        jsr credential
        ldy #1
        lda (ptr2),y
        ora (ptr2)
        beq grant
        ldy #4
        lda (ptr1),y
        cmp (ptr2)
        bne groups
        iny
        lda (ptr1),y
        ldy #1
        cmp (ptr2),y
        bne groups
        ; Owner rwx is split across the mode bytes.
        lda (ptr1),y
        lsr
        lda (ptr1)
        ror
        ror
        ror
        ror
        ror
        ror
        bra test
groups: ldy #6
        lda (ptr1),y
        sta tmp2
        iny
        lda (ptr1),y
        tax
        ldy #2
        lda (ptr2),y
        cmp tmp2
        bne extra
        iny
        txa
        cmp (ptr2),y
        beq member
extra:  jsr consoleID
        ldy #36
loop:   lda (ptr2),y
        cmp tmp2
        bne skip
        iny
        txa
        cmp (ptr2),y
        beq member
        dey
skip:   iny
        iny
        cpy #44
        bne loop
        lda (ptr1)
        bra test
member: lda (ptr1)
        lsr
        lsr
        lsr
test:   and tmp1
        cmp tmp1
        bne deny
grant:  lda #1
        ldx #0
        rts
deny:   lda #0
        tax
        rts
.endproc

; BRK stat: copy mode, nlink, uid, gid and byte length from one
; resident V7 record. Convert the PDP-11 length to little endian.
.export _statOwner
.proc _statOwner
        jsr _inodeAddress
        cpx #0
        beq failed
        sta ptr1
        stx ptr1+1
        ldy #7
copy:   lda (ptr1),y
        sta $9f84,y
        dey
        bpl copy
        ldy #10
        lda (ptr1),y
        sta $9f8e
        iny
        lda (ptr1),y
        sta $9f8f
        ldy #8
        lda (ptr1),y
        sta $9f90
        iny
        lda (ptr1),y
        sta $9f91
        ldx #0
        txa
        rts
failed: lda #$ff
        rts
.endproc
 .include "compact12.inc"
