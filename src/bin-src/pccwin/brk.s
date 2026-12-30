; Native PCC int overlay(int slot), linked immediately after crt0.o.
; Slots are fixed-size, zero-padded records in the absolute .ov path.
; Only resident code may call this entry. On failure the window must
; be considered invalid, even if some of the slot was already read.
.setcpu "65C02"
.segment "CODE"
.org $8006

ARG   = $9f04
COUNT = $9f05
PATH  = $9f10
DATA  = $9f80

_overlay:
        jmp entry
slots:  .byte 0                 ; +3, filled by ldwin
window: .word 0                 ; +4, start of the shared code window
stride: .word 0                 ; +6, multiple of 128 bytes
path:   .res 48,0               ; +8, includes terminating NUL
.assert * = $803e, error, "PCC BRK overlay header layout"

slot:   .byte 0
fd:     .byte 0
blocks: .byte 0

entry:  cpx #0                  ; Reject negative and wrapped indices.
        bne invalid
        cmp slots
        bcs invalid
        sta slot
        lda stride
        asl                     ; low seven bits must be zero
        bne invalid
        lda stride+1
        rol                     ; blocks = stride / 128
        bcs invalid
        beq invalid
        cmp #57
        bcs invalid
        sta blocks

        ; A private descriptor makes a failed load safe to retry.
        ldx #47
:       lda path,x
        sta PATH,x
        dex
        bpl :-
        stz ARG                 ; read-only
        brk
        .byte 5
        cmp #$ff
        bne opened
invalid:
        lda #$ff
        tax
        rts

opened: sta fd
        sta ARG
        ; The mailbox holds a little-endian 32-bit absolute offset.
        ; Even 255 * 7168 fits in three bytes.
        stz DATA
        stz DATA+1
        stz DATA+2
        stz DATA+3
        ldx slot
        beq seek
offset: clc
        lda DATA
        adc stride
        sta DATA
        lda DATA+1
        adc stride+1
        sta DATA+1
        bcc :+
        inc DATA+2
:       dex
        bne offset
seek:   brk
        .byte 19
        cmp #0
        bne failed

        ; The target operand is private to this process. No PCC zero
        ; page registers are borrowed across a blocking system call.
        lda window
        sta store+1
        lda window+1
        sta store+2
read:   lda fd
        sta ARG
        lda #128
        sta COUNT
        brk
        .byte 3
        cmp #128                ; A short record is not executable.
        bne failed
        ldy #127
copy:   lda DATA,y
store:  sta $ffff,y
        dey
        bpl copy
        lda store+1
        eor #$80
        sta store+1
        bmi :+
        inc store+2
:       dec blocks
        bne read
        lda #0
        bra close
failed: lda #$ff
close:  pha
        lda fd
        sta ARG
        brk
        .byte 6
        pla
        tax
        rts
