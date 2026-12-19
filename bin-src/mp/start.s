; Scheduled MP1 startup. Private zero page $20-$5f and stack below $9b00.
.setcpu "65C02"
.importzp sp
.import _entry
.export _getfd, _putfd, _openfd, _leave, _touchfd
.segment "STARTUP"
        jmp start
        .byte "MP1"
        .word 0 ; inode supplied by the kernel
start:  stz sp
        lda #$9b
        sta sp+1
        jsr _entry
_leave: sta $9f04
        brk
        .byte 60
        brk
        .byte 1
_getfd: brk
        .byte 3
        rts
_putfd: brk
        .byte 4
        rts
_openfd: brk
        .byte 5
        rts
_touchfd: brk
        .byte 61
        rts
.export _pathop
_pathop: brk
        .byte 62
        rts
.export _closefd
_closefd: brk
        .byte 6
        rts
; Services de processus : délai en secondes et requêtes du terminal.
.export _sleepfd, _query
_sleepfd: brk
        .byte 35
        rts
_query: brk
        .byte 65
        rts
.export _seekfd
_seekfd: brk
        .byte 19
        rts
; Only a resident routine can replace the instruction window.
.export _mpmap, _mpfork, _mpwait, _mpyield, _mpexec
.export _mpmap16
_mpmap: ldx #0
_mpmap16: stx $9f05
        sta $9f04
        brk
        .byte 81
.ifdef NATIVE_WINDOWS
        cmp #0
        bne :+
        jsr install_code
:       
.endif
        rts
_mpfork:brk
        .byte 2
.ifdef NATIVE_WINDOWS
        cmp #0
        bne :+
        jsr install_code
:
.endif
        rts
_mpwait:brk
        .byte 7
        rts
_mpyield:
        brk
        .byte 0
        rts
_mpexec:brk
        .byte 75
        rts

.ifdef NATIVE_WINDOWS
.import _bank_selector
install_code:
        php
        sei
        lda $9f0e
        sta _bank_selector
        beq done_install
        sta $c073
        stz $c005
        ldx #0
:       .repeat 8,i
        lda $9000+i*$100,x
        sta $9000+i*$100,x
        .endrepeat
        inx
        bne :-
        stz $c004
        stz $c073
done_install:
        plp
        lda #0
        rts
.endif
