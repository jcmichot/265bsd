; WIP5 ABI. A sequential root read goes straight to the destination.
; Ordinary inode/indirect cache traffic and temporary-file slots stay separate.
.setcpu "65C02"
credit=$68b6
pending=$68b7
early=$665c
.segment "READ"
.org $421f
        jmp $1287
.segment "STREAM"
.org $550f

; Only delay an indirect leaf for a full append with another reserved
; sector, within the SAME indirect leaf. No refill, metadata
; allocation, or partial-sector read can displace the parent in this case.
link:   lda early
        beq now
        lda credit
        beq now
        lda $6647
        cmp #4
        bcc now
        lda ($80)
        cmp #127
        bcs now
        jsr $40ee
        bcc now
        lda #1
        sta pending
        rts
now:    stz pending
        jmp $542c

; An interrupted or short allocation may leave the last parent pending.
; Refuse to publish the inode if its parent could not be made durable.
flush:  lda pending
        beq clear
        jsr now
        tax
        beq failedFlush
clear:  lda credit
        rts
failedFlush:
        stz credit
        dec
        rts
.segment "PARENT"
.org $452e
        jmp link
.segment "FINISH"
.org $43ff
        jsr flush
        bmi failed
        beq settled
        stz credit
        jsr $2d15
        tax
        beq failed
settled:lda $6650
        beq result
        lda $6651
        ora $6652
        beq result
        jsr $42ef
        tax
        beq failed
result: lda $6651
        ldx $6652
        rts
failed: jmp $3f9b

; A freshly allocated leaf cannot alias a live parent. Avoid the old
; low-byte-only cache eviction. Overwrites keep conservative invalidation.
.segment "CACHE"
.org $4273
        ldx early

; Blocks 10,138,16522 begin the three indirect regions. A pending
; write guarantees that the next sector is in the same leaf. Reuse
; the verified parent instead of walking back down from the inode.
.segment "MAP"
.org $3e92
        lda $663d
        ldx pending
        bne reuse
        ldx $663e
        bne multi
        cmp #10
        bcs indirect
        sta $88
        asl
        adc $88
        adc #13
        bra mapped
indirect:
        cmp #138
        bcs multi
        sbc #9          ; carry clear, subtract ten
        sta $663d
        inx
        lda #43
        bra mapped
multi:  jsr levels
mapped: sta $6643
        stx $6642
        jsr $3ee0
        iny
        lda ($88),y
        tax
        dey
        lda ($88),y
        jmp $3f60
reuse:  stx $6642
        sec
        sbc #10
        sta $663d
        jmp resume

.segment "FAST"
.org $54d1
levels: sec
        sbc #138
        sta $663d
        txa
        sbc #0
        ldx #2
        ldy #46
        cmp #64
        bcc double
        sbc #64
        inx
        ldy #49
double: sta $663e
        tya
        rts
resume: lda $f8e3
        ldx $f8e4
        jmp $3f60

; Preserve the small machine hash, including the temporary file exclusion.
; Y selects inode pages versus ordinary data. All four callers immediately
; rebuild X from twice the slot number.
.segment "SLOT"
.org $4f7d
        eor $f8e4
        ldy $f8e4
        bra common
dataSlot:
        ldy #4
common:
        ldx $eff6
        cpx #8
        bcc small
        jmp large
small:  bit #64
        beq :+
        eor #8
:       cpx #6
        bcc short
        and #63
        cmp #32
        bcs ready
short:  and #31
        cmp #24
        bcc checkTmp
        and #23
checkTmp: jmp temporary
ready:  rts
.segment "DROP"
.org $4281
        jsr dataSlot
.segment "LARGE"
.org $4b68
large:  cpy #4
        bcs streamSlot
        and #7
        ora #64
        rts
streamSlot:
        and #127
        ora #32
        rts

; The V7 buffer is fixed. Keep the slot on the hardware stack across
; cc65 argument pushes and avoid spilling a constant pointer in ZP.
.segment "AUX"
.org $5461
        phy
        jsr $5ff8
        pla
        pha
        lsr
        lsr
        lsr
        lsr
        lsr
        tax
        beq :+
        lda $66d4,x
:       jsr $5ff8
        pla
        and #31
        asl
        adc #32
        jsr $5ff8
        lda #0
        ldx #$69
        jmp $51e7
temporary:
        cmp #4
        bcs :+
        ldy $f8e9
        beq :+
        ora #4
:       rts
