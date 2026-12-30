.export _probe_pid
.code
_probe_pid:
        brk
        .byte 20
        ldx #0
        rts
