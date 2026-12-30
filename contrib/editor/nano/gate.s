.setcpu "65C02"
.import _entry, _service
.export _run
.segment "STARTUP"
    jmp _entry
    jmp callback
.segment "BSS"
host: .res 32
guest: .res 32
.segment "CODE"
; rc0:rc1 and c_sp share $80:$81. The compiler-generated call frames
; grow down from the current stack, including during synchronous callbacks.
_run:
    ldx #31
:   lda $80,x
    sta host,x
    dex
    bpl :-
    jsr $8100
    ldx #31
:   lda host,x
    sta $80,x
    dex
    bpl :-
    rts
callback:
    ldx #31
:   lda $80,x
    sta guest,x
    dex
    bpl :-
    jsr _service
    ldx #31
:   lda guest,x
    sta $80,x
    dex
    bpl :-
    rts
