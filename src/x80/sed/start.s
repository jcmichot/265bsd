; The compiler and its runtime are overwritten by the V7 interpreter.
; The return address of read() must be in the first, resident page.
.setcpu "65C02"
.segment "STARTUP"
.ifdef RUN
.import _run
        jmp _run
.else
.import _prepare, _runner, _readfn, pushax, pushl0
        bra start
        .res 4,0
start:  jsr _prepare
        cmp #0
        bne fail
        ; cc65 fastcall read(ino,0,$8100,$3300). Do not return through
        ; any runtime helper in the replaced address range.
        lda _runner
        ldx _runner+1
        jsr pushax
        jsr pushl0
        lda #0
        ldx #$81
        jsr pushax
        lda #0
        ldx #$33
        jsr transfer
        cmp #0
        bne fail
        cpx #$33
        bne fail
        jmp $8100
transfer: jmp (_readfn)
fail:   lda #2
        ldx #0
        rts
.endif
