; Shared console state in the Language Card. AUX0 contains read-only code.
; Operations: 0 stream, 2 poll, 3 move (A row,Y column), 4 literal cell.
.export _serial, _serput, _serget
_serial = $e062
width = $e063
height = $e064
cx = $e065
cy = $e066
port = $e067
origin = $e068
addrlo = $e06a
addrhi = $e06b
iac = $e06c
pending = $e06d
.segment "CODE"
_serput:
        ldx #0
        jmp $d0d0
_serget:
        lda _serial
        cmp #2
        bcs :+
        lda #0
        rts
:       ldx #2
        jmp $d0d0
.segment "TTY"
        cpx #5
        bne :+
        jsr escapeTTY
        lda #'K'
        jmp sendTTY
:       cpx #2
        bne :+
        jmp pollTTY
:       cpx #3
        bne :+
        sta cy
        sty cx
        jmp position
:       cpx #4
        bne stream
        pha
        lda _serial
        cmp #1
        beq :+
        pla
        bpl rawSpace
        and #127
        jmp sendTTY
rawSpace:
        lda #$1b
        jsr sendTTY
        lda #'['
        jsr sendTTY
        lda #'7'
        jsr sendTTY
        lda #'m'
        jsr sendTTY
        lda #32
        jsr sendTTY
        lda #$1b
        jsr sendTTY
        lda #'['
        jsr sendTTY
        lda #'m'
        jmp sendTTY
:       pla
        eor #128
        jsr vidWrite
        inc cx
        rts
stream: cmp #12
        bne :+
        jmp eraseTTY
:       cmp #8
        beq backTTY
        cmp #10
        beq newlineTTY
        pha
        lda _serial
        cmp #1
        beq :+
        pla
        jsr sendTTY
        bra advanceTTY
:       pla
        and #127
        jsr vidWrite
advanceTTY:
        inc cx
        lda cx
        cmp width
        bcs newlineTTY
        lda _serial
        cmp #1
        bne doneTTY
        jmp position
backTTY:
        lda cx
        beq :+
        dec cx
        jmp position
:       lda cy
        beq doneTTY
        dec cy
        lda width
        dec
        sta cx
        jmp position
newlineTTY:
        stz cx
        lda _serial
        cmp #1
        beq :+
        lda #13
        jsr sendTTY
        lda #10
        jsr sendTTY
:       inc cy
        lda cy
        cmp height
        bcc :+
        dec cy
        lda _serial
        cmp #1
        bne doneTTY
        clc
        lda origin
        adc width
        sta origin
        lda origin+1
        adc #0
        and #15
        sta origin+1
        ldy #12
        jsr crtcPair
        jsr blankLine
:       lda _serial
        cmp #1
        bne doneTTY
        jmp position
doneTTY:rts
eraseTTY:
        stz cx
        stz cy
        lda _serial
        cmp #1
        beq @vid
        jsr escapeTTY
        lda #'2'
        jsr sendTTY
        lda #'J'
        jsr sendTTY
        bra position
@vid:   stz origin
        stz origin+1
        ldy #12
        jsr crtcPair
:       jsr blankLine
        inc cy
        lda cy
        cmp height
        bcc :-
        stz cy
        bra position
blankLine:
        lda #32
        jsr vidWrite
        inc cx
        lda cx
        cmp width
        bcc blankLine
        stz cx
        rts
position:
        lda _serial
        cmp #1
        beq @vid
        jsr escapeTTY
        lda cy
        jsr coord
        lda #';'
        jsr sendTTY
        lda cx
        jsr coord
        lda #'H'
        jmp sendTTY
@vid:   jsr vidAddress
        ldy #14
crtcPair:
        ldx port
        tya
        sta $c080,x
        cmp #12
        beq @start
        lda addrhi
        sta $c081,x
        lda #15
        sta $c080,x
        lda addrlo
        sta $c081,x
        rts
@start: lda origin+1
        sta $c081,x
        lda #13
        sta $c080,x
        lda origin
        sta $c081,x
        rts
vidAddress:
        clc
        lda cx
        adc origin
        sta addrlo
        lda origin+1
        adc #0
        sta addrhi
        ldy cy
        beq @mask
:       clc
        lda addrlo
        adc width
        sta addrlo
        bcc :+
        inc addrhi
:       dey
        bne :--
@mask:  lda addrhi
        and #15
        sta addrhi
        rts
vidWrite:
        pha
        jsr vidAddress
        lda $74
        pha
        lda $75
        pha
        lda $c017
        pha
        stz $c00b
        bit $cfff
        stz $74
        lda port
        lsr
        lsr
        lsr
        lsr
        ora #$c0
        sta $75
        lda ($74)
        ldx port
        lda addrhi
        ora #$70
        sta $c082,x
        ldy addrlo
        tsx
        lda $0104,x
        sta $cc00,y
        bit $cfff
        pla
        bmi :+
        stz $c00a
:       pla
        sta $75
        pla
        sta $74
        pla
        rts
escapeTTY:
        lda #27
        jsr sendTTY
        lda #'['
        jmp sendTTY
coord:  inc
        cmp #100
        bcc @tens
        sbc #100
        pha
        lda #'1'
        jsr sendTTY
        pla
        bra @always
@tens:  cmp #10
        bcc @digit
@always:ldx #'0'
:       cmp #10
        bcc :+
        sbc #10
        inx
        bra :-
:       pha
        txa
        jsr sendTTY
        pla
@digit: ora #'0'
        jmp sendTTY
sendTTY:
        ldx port
        ldy _serial
        cpy #3
        beq netPut
        pha
        ldy #0
:       lda $c089,x
        and #16
        bne :+
        dey
        bne :-
        pla
        rts
:       pla
        sta $c088,x
        rts
pollTTY:
        ldx port
        lda _serial
        cmp #3
        bne :+
        jmp netGet
:
        lda $c089,x
        and #8
        beq :+
        lda $c088,x
        and #127
:       rts
.include "teltty.inc"

; BRK 54. Return an atomic size snapshot or position the active display.
.segment "CODE"
.export _termCall
_termCall:
        lda $9f04
        bne @move
        lda width
        sta $9f80
        lda height
        sta $9f81
        bra @ok
@move:  cmp #1
        bne @error
        ldy $9f81
        cpy width
        bcs @error
        lda $9f80
        cmp height
        bcs @error
        ldx _serial
        beq @apple
        ldx #3
        jsr $d0d0
        bra @ok
@apple: tax
        sty _pos
        stz _pos+1
        txa
        beq @ok
        lda _pos
@next:  clc
        adc #80
        bcc :+
        inc _pos+1
:       dex
        bne @next
        sta _pos
@ok:    lda #0
        rts
@error: lda #255
        rts
