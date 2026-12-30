launchStart:
; Main memory MP1 loader. No stack access while ALTZP selects the guest.
        jmp start
        .byte "MP1"
        .word 0
start:  lda #10
        sta $9f04
        brk
        .byte 91
        cmp #0
        beq acquired
        ldx #msgend-msg-1
copy:   lda msg,x
        sta $9f80,x
        dex
        bpl copy
        lda #1
        sta $9f04
        lda #msgend-msg
        sta $9f05
        brk
        .byte 4
fail:   lda #126
        sta $9f04
        brk
        .byte 60
acquired:
        lda $9f80
        sta selector
        lda $9f95
        sta shadow
        ldx #19
:       lda $9f81,x
        sta $8a00,x
        dex
        bpl :-
        stz chunk
next:
.if DIRECT
        lda #81
        sta $9af2
        jsr activity
.endif
        lda chunk
        cmp #19
        beq skip
        cmp #24
        beq skip
        cmp #25
        beq skip
        clc
        jsr loadChunk
        cmp #0
        bne fail
        sei
        stz $c000
        lda selector
        sta $c073
        lda chunk
        asl
        asl
        asl
        cmp #$d0
        bcc low
        stz $c009
        bit $c08b
        bit $c08b
low:    sta $73
        stz $70
        stz $72
        lda #$90
        sta $71
        stz $c005
        ldy #0
page:   lda $73
        cmp #2
        bcc advance
byte:   lda ($70),y
        sta ($72),y
        iny
        bne byte
advance:
        inc $73
        inc $71
        lda $71
        cmp #$98
        bne page
        stz $c004
        stz $c008
        stz $c073
skip:   inc chunk
        lda chunk
        cmp #32
        bcs ready
        jmp next
ready:  sei
        ldx #0
mirror:
        .repeat 3,i
        lda bridge+i*$100,x
        sta $9800+i*$100,x
        .endrepeat
        inx
        bne mirror
 .if DIRECT
        ; The mirror replaces the process environment. Relocate its
        ; strings below the software stack and rebase all live pointers.
        lda selector
        sta $c073
        stz $c005
:       lda $9b00,x
        sta $7900,x
        lda $9c00,x
        sta $7a00,x
        inx
        bne :-
        stz $c004
        stz $c073
:       lda $9da9,x
        beq :+
        sec
        sbc #$22
        sta $9da9,x
        inx
        inx
        bra :-
:       ldx #0
        ; Install the shared gate and the compact vector dispatch table.
:       lda $8d00,x
        sta $9b00,x
        lda $8e00,x
        sta $9c00,x
        inx
        bne :-
        ldx #$a0
:       lda #$20
        sta $9c00,x
        lda #$15
        sta $9c01,x
        lda #$9b
        sta $9c02,x
        inx
        inx
        inx
        cpx #$fa
        bne :-
        ldx #0
 .endif
        lda selector
        ; Install the cache read trampoline into each private bank.
        ldy #19
cache:  lda $8a00,y
        sta $c073
        stz $c005
:       lda $8700,x       ; Trusted verifier, outside all 22 page slots.
        sta $0200,x
        .repeat 5,i
        lda $9800+i*$100,x
        sta $9800+i*$100,x
        .endrepeat
        inx
        bne :-
        stz $c004
        dey
        bpl cache
 .if DIRECT
:       lda $8e00,x
        sta $9c00,x
        inx
        bne :-
 .endif
        lda selector
        sta $9af0
        sta $c073
        stz $c005
clone:
        .repeat 6,i
        lda $9800+i*$100,x
        sta $9800+i*$100,x
        .endrepeat
        inx
        bne clone
        jmp $9800
selector: .byte 0
chunk:  .byte 0
msg:    .byte "GNU Bash needs 4 MiB RAMWorks (28 free high banks)",10
msgend:
bridge: .incbin "bridge"
.res $500-(*-launchStart),0
.include "fork.s"
.include "cache.inc"
.include "far.inc"

.if DIRECT
.res $d00-(*-launchStart),0
.incbin "direct"
.res $f00-(*-launchStart),0
.include "spinner.inc"
.endif
zeroPages: .incbin "zero.bin"

; Reconstruct all-zero 2 KiB chunks locally. The staging window
; remains in main RAM until the original bank copy starts.
loadChunk:
        tax
        lda zeroPages,x
        beq diskChunk
        ldx #0
:       .repeat 8,i
        stz $9000+i*$100,x
        .endrepeat
        inx
        bne :-
        lda #0
        rts
diskChunk:
        txa
        clc
        adc #<FIRST
        sta $9f04
        lda #>FIRST
        adc #0
        sta $9f05
        brk
        .byte 81
        rts

; BRK 81, direct MP1. Transfer 8 x 256 bytes from MAIN into RAMWorks.
; The two pointers are page aligned. Preserve their original final values.
.res $fc0-(*-launchStart),0
        ldx #8
        ldy #0
:       .repeat 8
        lda ($74),y
        sta ($72),y
        iny
        .endrepeat
        bne :-
        inc $73
        inc $75
        dex
        bne :-
        rts
