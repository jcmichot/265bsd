; ABI 071 : pile C en dessous des arguments, page zéro privée $20-$5f.
.setcpu "65C02"
.importzp sp
.import _entry
.export _getfd, _putfd, _openfd, _leave, _touchfd
.segment "STARTUP"
        jmp start
        .res 3,0
start:  stz sp
        lda #$9d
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
