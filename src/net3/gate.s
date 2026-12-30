; 0.27.39 hybrid. The new sector dispatcher runs below the X80 window.
; The installer verifies the original code and resolves the symbols.
.setcpu "65C02"
.include "symbols.inc"
.segment "CODE"
.export routeBlock,caseMode,accessInode
; One 64 KiB read window per mount. The tag is the virtual sector >> 7.
tags    = $68e0
wanted  = $68f0
base    = $68f2
tag     = $68f4
page    = $68f5
sector  = $68f6
action  = $68f7
savedZP = $68c0
result  = $68fa

routeBlock:
    ldy _mountedPro
    cpy #5
    bcs network
    jmp _readSecondary
network:
    sta wanted
    stx wanted+1
    stz _cached
    stz _cached+1
    stz _second
    ldy $e0f0
    tya
    asl
    tay
    lda $e0b0,y
    sta base
    lda $e0b1,y
    sta base+1
    ; Index sector 2..17 for inodes, 1026..1132 for directory or bmap.
    cpx #8
    bcs file
    cpx #0
    bne table
    lda wanted
    cmp #2
    bcc fail
    cmp #18
    bcs fail
    sec
    sbc #2
    bra read
table:
    cpx #4
    bne fail
    lda wanted
    cmp #2
    bcc fail
    cmp #109
    bcs fail
    adc #30
    bra read
file:
    cpx #128
    bcs fail
    lda wanted
    asl
    txa
    rol
    sta tag
    ldy $e0f0
    cmp tags,y
    beq hit
    lda #0
    sta tags,y
    jsr fill
    beq fail
    ldy $e0f0
    lda tag
    sta tags,y
hit:
    lda wanted
    and #127
    clc
    adc #208
    bra address
read:
    clc
address:
    ; Carry contains bit 8 of the index-relative block number.
    ldx #0
    bcc :+
    inx
:   clc
    adc base
    sta $46
    txa
    adc base+1
    sta $47
    stz $44
    lda #>_cache
    sta $45
    lda #1
    sta $42
    jsr _disk
    cmp #0
    bne fail
    lda #1
    bra done
fail:
    lda #0
done:
    ldx #128
    stx _second
    ldx #0
    cmp #0
    rts

; Save all user pages, including writable code, before loading the
; protocol-specific reader. No recursion through the VFS at this level.
fill:
    lda _readOnly
    bne denied
    lda $c013
    bmi denied
    ldx #172
    lda #2
    jsr move
    bne denied
    stz result
    ldx #140
    lda #1
    jsr move
    bne restore
    ; Save caller's compiler registers as well as the software stack.
    ldx #25
:   lda $80,x
    sta savedZP,x
    dex
    bpl :-
    lda _cursor
    pha
    lda _cursor+1
    pha
    stz sp
    lda #$c0
    sta sp+1
    jsr $8000
    sta result
    pla
    sta _cursor+1
    pla
    sta _cursor
    ldx #25
:   lda savedZP,x
    sta $80,x
    dex
    bpl :-
restore:
    ldx #172
    lda #1
    jsr move
    ; Never execute a half-restored program after a failing disk read.
    bne restore
    lda result
    rts
denied:
    lda #0
    rts
move:
    sta action
    stx sector
    lda #$80
    sta page
more:
    lda action
    sta $42
    stz $44
    lda page
    sta $45
    clc
    lda sector
    adc base
    sta $46
    lda base+1
    adc #0
    sta $47
    jsr _disk
    cmp #0
    bne endMove
    inc sector
    inc page
    inc page
    lda page
    cmp #$c0
    bne more
    lda #0
endMove:
    rts

; Only ProDOS and DOS names are folded. Preserve the byte in A.
caseMode:
    ldx _mountedPro
    cpx #5
    bcc :+
    ldx #0
:   cpx #0
    rts

; A non-root search after chdir may pass an encoded handle.
accessInode:
    cpx #$40
    bcc local
    cpx #$80
    bcs local
    jsr _decodeVolume
    jsr _inodeAddress
    stz _second
    rts
local:
    jmp _inodeAddress

; The three X80-20 editors guard their inode-based local save routine.
; A/X is the inode. Carry set rejects devices and non-network volumes.
; On a network volume mode 0444 also prevents the legacy in-place save.
.export editorGuard
editorGuard:
    cpx #$40
    bcs secondary
    cmp #1
    txa
    sbc #$20
    rts
secondary:
    cpx #$80
    bcs reject
    txa
    lsr
    lsr
    and #15
    tay
    lda $e0d0,y
    cmp #5
    beq allow
    cmp #6
    beq allow
reject:
    sec
    rts
allow:
    clc
    rts
