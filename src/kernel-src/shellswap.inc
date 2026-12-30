; The language card remains visible with RAMRD/RAMWRT switched.
; Exchange $e400..$ed9f with AUX0 $6260..$6bff. Only the shell uses
; this gate. The parser overlay sees the same word pointers as sh.
.assert _tasks=$e400,lderror,"task/shell window moved"
.segment "TASKDATA"
.export _shellBusy
_shellBusy: .res 1
; Only the first 4*39 bytes overlap live task slots on a 128 KiB IIe.
; Reserve one 512-byte temporary page there, five on expanded machines.
.segment "KCONST"
.import _poolUsed
.export _reserveTaskPages
.proc _reserveTaskPages
        ldx #5
        lda _bankCount
        cmp #1
        bne :+
        ldx #1
:       stx _poolUsed
        txa
        asl
        tax
        lda #$fe
:       sta _cache+1,x
        dex
        bne :-
        rts
.endproc
.segment "KCONST"
.export _script: absolute, _pool: absolute, _shellWords: absolute, _typ: absolute
_script = $e400
_pool = $e800
_shellWords = $ec80
_typ = $ed40
.importzp ptr2
.proc exchangeShell
        ldy #$60
        lda #$62
        sta ptr2+1
        stz ptr2
        lda #$e3
        sta ptr1+1
        lda #$a0
        sta ptr1
page:   php
        sei
loop:   lda (ptr1),y
        tax
        stz $c003
        lda (ptr2),y
        stz $c002
        sta (ptr1),y
        stz $c005
        txa
        sta (ptr2),y
        stz $c004
        iny
        bne loop
        plp
        ; First pass exchanges 160 bytes, covering all four records.
        lda _bankCount
        cmp #1
        beq done
        inc ptr1+1
        inc ptr2+1
        lda ptr2+1
        cmp #$6c
        bne page
done:   rts
.endproc

.segment "BSS"
swapNeeded: .res 1
.segment "SH"
.export _sh,_runExternal
.import _shellBody,_execute
_sh:    pha
        phx
        ; At 128 KiB only script[] overlaps the live process table.
        ; Interactive commands use the pool and token slots above it.
        lda _bankCount
        dec
        sta swapNeeded
        jsr enterShell
        plx
        pla
        jsr _shellBody
        jmp maybeSwap
_runExternal:
        jsr maybeSwap
        jsr _execute
enterShell:
        jsr _groupPresent
        sta _shellBusy
maybeSwap:
        lda swapNeeded
        bne swap
        rts
.export _enableScript
_enableScript:
        lda swapNeeded
        bne ready
        inc swapNeeded
swap:   jmp exchangeShell
ready:  rts
