; Scheduled MP1 startup. Private zero page $20-$5f and stack below $9800.
.setcpu "65C02"
.importzp sp
.import _entry
.export _getfd, _putfd, _openfd, _leave, _touchfd
.segment "STARTUP"
        jmp start
        .byte "B32"
        .word 0 ; reserved
start:  stz sp
        lda #$98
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

        rts
.import _top
_mpfork:
        ; Round the private break up to a page. Zero means copy fully.
        lda _top
        cmp #1
        lda _top+1
        adc #0
        sta $9f05
        brk
        .byte 2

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


.import __BSS_RUN__, __BSS_SIZE__
.export _heapbase
_heapbase:
        lda #<(__BSS_RUN__+__BSS_SIZE__)
        ldx #>(__BSS_RUN__+__BSS_SIZE__)
        rts
