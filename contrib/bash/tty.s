; Console-only BRK services. Return byte in A.
.export _rawkey
_rawkey: brk
    .byte 82
    rts
.export _accept
_accept: brk
    .byte 83
    rts
.export _submit
_submit: brk
    .byte 84
    rts
.export _recall
_recall: brk
    .byte 85
    rts
.export _expandtab
_expandtab: brk
    .byte 86
    rts
.export _nextjob
_nextjob: brk
    .byte 87
    rts
.export _display
_display: brk
    .byte 88
    rts
.export _redraw
_redraw: brk
    .byte 89
    rts
.export _accepted
_accepted: brk
    .byte 90
    rts
