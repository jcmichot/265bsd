; The scheduler enters here before it restores the interrupted registers.
; Never run cc65 code while a bank switch or library helper is in progress.
.export _notify, _caught
.segment "BSS"
.ifdef AUX_GUEST
_caught=$9e00
.else
_caught: .res 32
.endif
.segment "CODE"
_notify:
        tax
        lda #1
        sta _caught,x
        rts
