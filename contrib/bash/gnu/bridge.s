; Identical instructions on both sides of RAMRD switches.
.export trap,dispatch,resume
selector=$9af0
saved=$9af1
op=$9af2
result=$9af3
.macro mailbox
        lda $9f04
        sta $9f04
        lda $9f05
        sta $9f05
        ldx #47
:       lda $9f10,x
        sta $9f10,x
        dex
        bpl :-
        ldx #127
:       lda $9f80,x
        sta $9f80,x
        dex
        bpl :-
.endmacro
bridgeStart:
        stz $c003
        stz $c009
        ldx #$ff
        txs
        lda #<trap
        sta $fffe
        lda #>trap
        sta $ffff
        ldx #$5f
:       stz $00,x
        dex
        bpl :-
        ldx #31
:       stz $9e00,x
        dex
        bpl :-
        jmp $8000
; The supervisor receives signals before the BRK return. Keep Readline
; and C handlers out of the scheduler's stack and record delivery only.
notify: tax
        lda selector
        sta $c073
        stz $c005
        lda #1
        sta $9e00,x
        sta $9e00       ; Slot zero means at least one pending signal.
        stz $c004
        stz $c073
        rts
trap:   pha
        phx
        phy
        tsx
        lda $0105,x
        sec
        sbc #1
        sta $70
        lda $0106,x
        sbc #0
        sta $71
        lda ($70)
        stz $c004
        sta op
        stx saved
        cmp #81
        beq window
        cmp #3          ; read has no input buffer to marshal
        beq window
        mailbox
        lda ($70)
        cmp #75
        bne copied
        jmp marshal
window: lda $9f04
        sta $9f04
        lda $9f05
        sta $9f05
copied:
        stz $c002
        stz $c008
        stz $c073
        ldx #$ff
        txs
dispatch:
.if DIRECT
        jsr $8f00       ; Activity indicator returns the original opcode.
.else
        lda op
.endif
        cmp #81
        bne normal
        jsr locate
        beq disk
        ; Only data pages and legacy library overlays need staging.
        stz $c003
        ldx #8
        ldy #0
:       .repeat 2
        lda ($72),y
        sta ($74),y
        iny
        .endrepeat
        bne :-
        inc $73
        inc $75
        dex
        bne :-
        stz $c002
        lda #0
        jmp resume
disk:
.ifdef HACK_TRIM
        jsr $8a14       ; encode the zero suffix only on a cache miss
.else
        jmp $8670       ; Probe the page only after a local directory miss.
.endif
.export disk_read
disk_read:
        lda #81
normal:
        cmp #$ff
        beq unsupported
        cmp #48
        bne invoke
        ldx $9f81
        bne handler
        ldx $9f80
        cpx #2
        bcc invoke
handler:
        ldx #<notify
        stx $9f80
        ldx #>notify
        stx $9f81
invoke: jsr $8500
        sei
        cmp #0
        bne resume
        lda op
        cmp #81
        bne success
        jsr locate
        lda $8a00,x
        sta ($76)
        stz $c005
        ; AUX writes, MAIN reads and stack. Copy the cold page in MAIN.
        jsr $8fc0
        stz $c004
success:lda #0
        bra resume
unsupported:
        lda #255
resume: sei
        sta result
        lda selector
        sta $c073
        stz $c005
        lda op
        cmp #81
        bne regular
.if DIRECT
        lda $9f05
        cmp #>DIRECT
        bcc native
        bne copy_window
        lda $9f04
        cmp #<DIRECT
        bcs copy_window
native: lda ($76)
        sta $9c9f
        bra restore
copy_window:
        lda $9f04
        sta $9cfb
        lda $9f05
        sta $9cfc
.endif
        ldx #0
:       .repeat 8,i
        lda $9000+i*$100,x
        sta $9000+i*$100,x
        .endrepeat
        inx
        bne :-
        bra restore
regular:
        cmp #4          ; write returns its byte count in A only
        beq restore
        mailbox
restore:
        ldx saved
        lda result
        stz $c003
        stz $c009
        txs
        sta result
        ply
        plx
        pla
        lda result
        rti
; Each private bank holds 18 windows at $0800..$97ff.
; Valid bits live in the supervisor image and start cleared.
locate: lda $9f04
        sta $76
        lda $9f05
        clc
        adc #$88
        sta $77
        ldx #0
        lda $9f04
        ldy $9f05
        beq divide
        ldx #11
        clc
        adc #14
divide: cmp #22
        bcc found
        sbc #22
        inx
        bra divide
found:  cmp #18
        bcc :+
        inc a                   ; reserve $9800..$9fff for the bridge
:       inc a
        asl
        asl
        asl
        sta $73
        stz $72
        stz $74
        lda #$90
        sta $75
        lda $8a00,x
        sta $c073
        lda ($76)
        rts
.include "exec.s"
; One-page read trampoline, identical code in all snapshot banks.
.res $2d8-(*-bridgeStart),0
        stz $c003
        ldy #0
:       lda ($72),y
        sta $8b00,y
        iny
        bne :-
        stz $c002
        rts
.assert *-bridgeStart < $2f0,error,"bridge overflow"
; Process-bank vector 19. Tail-call the paired pointer store in slot 28.
.include "load.inc"
.res $2e9-(*-bridgeStart),0
        jsr load_ax
        jmp $9cf6
.ifdef HACK_TRIM
; Hack mirrors the entire bridge into each code bank. Keep the infrequent
; restore after selector/saved/op/result to free direct instruction space.
.res $2f4-(*-bridgeStart),0
        lda $43
        pha
        lda $40
        ldx $41
        ldy $42
        plp
        rts
.assert *-bridgeStart <= $300,error,"Hack restore overlaps MP1"
.endif

; Always reinstall this trampoline before examining any retained data.
.res $2f4-(*-bridgeStart),0
        stz $c003
        jsr $0200
        stz $c002
        rts
