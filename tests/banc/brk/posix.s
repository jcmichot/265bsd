; Service 91. FD=0 asks for stat(PATH), FD=1 asks for fstat(COUNT).
.setcpu "65C02"
.export _posixfd
.segment "CODE"
_posixfd:
    brk
    .byte 91
    rts
