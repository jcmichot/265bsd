; Pass a service number as the cc65 fastcall byte. MP1 keeps this small
; stub resident and private, even if a process yields inside the kernel.
.setcpu "65C02"
.export _brk65
.segment "CODE"
_brk65: sta opcode
        brk
opcode: .byte 0
        ldx #0
        rts
