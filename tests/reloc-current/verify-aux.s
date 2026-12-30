; Invoked by the exec probe. Compare getpid() with two nibbles
; exported by the old program, plus the complete argument and variable.
.setcpu "65C02"
.import _probe_pid
.export _entry
.code
_entry:
        jsr _probe_pid
        pha
        and #15
        clc
        adc #65
        cmp $9b12
        bne failed
        pla
        lsr
        lsr
        lsr
        lsr
        clc
        adc #65
        cmp $9b11
        bne failed
        ldx #5
:       lda arg,x
        cmp $9d00,x
        bne failed
        dex
        bpl :-
        ldx #16
:       lda env,x
        cmp $9b00,x
        bne failed
        dex
        bpl :-
        ldx #11
:       lda ok,x
        sta $9f80,x
        dex
        bpl :-
        lda #1
        sta $9f04
        lda #12
        sta $9f05
        brk
        .byte 4
        lda #0
        bra quit
failed: lda #1
quit:   sta $9f04
        brk
        .byte 60
arg:    .asciiz "after"
env:    .byte "TEST=private",0,"PID="
ok:     .byte "IDENTITY OK",10
