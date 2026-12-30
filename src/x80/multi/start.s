.setcpu "65C02"
.import _entry
.segment "STARTUP"
    jmp _entry
    .byte "MB1"
    .byte 0,0      ; minimum AUX count, cache frames (packer)
    .word 0        ; executable inode supplied by the kernel
    .word 0        ; total module count
    .res 10,0      ; external pack stem or empty for inline
    .byte 0        ; high bit requests adaptive caching, low bits reserve data
