; The supervisor uses $8b00 as a staging page outside the cache directory.
; A guest owns one low bank plus a snapshot for the shared language RAM.
; Cache hits never enter the kernel and do not require a snapshot.
guest=$9af0
request=$9af2
readPage=$9ad8
supervise:
        cmp #116
        beq :+
        cmp #117
        bne :++
:       jmp farAccess
:
        sta syscall
        cmp #2
        beq duplicate
        lda shared
        beq call
        jsr saveLC
call:   brk
syscall:.byte 0
        sei
        pha
        lda shared
        beq :+
        jsr loadLC
:       pla
        rts

duplicate:
        jsr saveLC
        lda #11
        sta $9f04
        brk
        .byte 91
        sei
        cmp #0
        beq reserved
        jsr loadLC
        lda #255
        rts
reserved:
        lda $9f80
        sta child
        lda $9f81
        sta childLC
        jsr loadLC
        lda #1
        sta shared
        ; Copy all low pages except ZP and the hardware stack.
        stz $72
        lda #2
        sta $73
copyLow:
        lda guest
        sta $c073
        jsr readPage
        lda child
        jsr writePage
        inc $73
        lda $73
        cmp #$c0
        bne copyLow
        ; ALTZP must be paired. No JSR, push or pull in this region.
        lda guest
        sta $c073
        stz $c009
        ldx #0
:       lda $0000,x
        sta $8b00,x
        lda $0100,x
        sta $8c00,x
        inx
        bne :-
        lda child
        sta $c073
:       lda $8b00,x
        sta $0000,x
        lda $8c00,x
        sta $0100,x
        inx
        bne :-
        stz $c008
        ; Initialize the child's independent language RAM snapshot.
        jsr copyFar
        lda shadow
        pha
        lda childLC
        sta shadow
        jsr saveLC
        pla
        sta shadow
        stz $c073
        brk
        .byte 2
        sei
        cmp #0
        bne parent
        lda child
        sta guest
        lda childLC
        sta shadow
        lda #0
parent: pha
        jsr loadLC
        pla
        rts

; Mirror the read trampoline at $9ad8 in every shadow bank.
saveLC: lda shadow
        sta $c073
        stz $c005
        ldx #0
:       lda $9a00,x
        sta $9a00,x
        inx
        bne :-
        stz $c004
        jsr initPage
saveNext:
        lda guest
        sta $c073
        stz $c009
        ldx #0
readLC: lda $d000,x
        sta $8b00,x
        inx
        bne readLC
        stz $c008
        lda shadow
        jsr writePage
        inc $73
        inc readLC+2
        bne saveNext
        stz $c073
        rts
loadLC: jsr initPage
loadNext:
        lda shadow
        sta $c073
        jsr readPage
        lda guest
        sta $c073
        stz $c009
        ldx #0
:       lda $8b00,x
writeLC:sta $d000,x
        inx
        bne :-
        stz $c008
        inc $73
        inc writeLC+2
        bne loadNext
        stz $c073
        rts
initPage:
        stz $72
        lda #$20
        sta $73
        lda #$d0
        sta readLC+2
        sta writeLC+2
        rts
writePage:
        sta $c073
        stz $c005
        ldy #0
:       lda $8b00,y
        sta ($72),y
        iny
        bne :-
        stz $c004
        rts
shadow: .byte 0
child:  .byte 0
childLC:.byte 0
shared: .byte 0
.assert *-launchStart <= $800,error,"supervisor overlaps cache directory"
