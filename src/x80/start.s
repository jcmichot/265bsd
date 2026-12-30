.setcpu "65C02"
.import _entry
.segment "STARTUP"
    jmp _entry
    .res 3,0
