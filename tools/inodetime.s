; Preserve explicit timestamps on V7 metadata writes (operation 2).
; The original API uses 0 for read and 1 for an ordinary stamped write.
; Use the same hot-inode invalidation, directory and sync paths for both.
.setcpu "65C02"
.org $2dbd
start:
        pha
        tax
        beq locate
        jsr $4660            ; clear hotIno
locate: jsr $2e1e            ; resolve inode and save sector pointer
        tax
        bne valid
        pla
        bra error
valid:  pla
        beq read
        pha
        jsr $2e2f            ; $88 = caller, $8a = cached inode
        ldy #1
        lda ($88),y
        and #$40
        beq metadata
        jsr $4faf            ; invalidate directory names
metadata:
        pla
        cmp #2
        beq compare
        jsr $5bbd
        jsr $0810            ; stamp
compare:
        jsr $2e2f
check:  lda ($88),y
        cmp ($8a),y
        bne copy
        dey
        bpl check
        bra ok
write:  lda ($88),y
copy:   sta ($8a),y
        dey
        bpl write
        ldx $f92e            ; joinSector
        bne ok
        jsr $542c            ; syncblk returns success or failure
        jmp $464e
read:   jsr $2e2f
loop:   lda ($8a),y
        sta ($88),y
        dey
        bpl loop
ok:     lda #1
        jmp $464e
error:  lda #0
        jmp $464e
        .res $2e1e-*, $ea
