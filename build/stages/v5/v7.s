; WIP4 ABI. A sequential root read goes straight to the destination.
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
; sector, within the SAME single-indirect block. No refill, metadata
; allocation, or partial-sector read can displace the parent in this case.
link:   lda early
        beq now
        lda credit
        beq now
        lda $6647
        cmp #4
        bcc now
        lda $f932
        bne now
        lda $f931
        cmp #137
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
