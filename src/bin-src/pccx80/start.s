; Native PCC startup for a foreground A_CALL command.
; The kernel invokes entry(Xapi *api) using the cc65 fastcall ABI.
; All absolute references here must be words (see build.py).
.setcpu "65C02"
.export _xstart, _exit, _x80api
.import _main

api     = $28
cursor  = $2a
command = 12                ; Xapi.command, see x80/abi.h
args    = 14                ; Xapi.arguments

_xstart:
        sta api
        stx api+1
        sta _x80api
        stx _x80api+1
        tsx
        stx savedsp
        ldy #command
        lda (api),y
        sta argv
        iny
        lda (api),y
        sta argv+1
        ldy #args
        lda (api),y
        sta cursor
        iny
        lda (api),y
        sta cursor+1

; X80's shell hands us a mutable, space-separated argument buffer.
; Keep the same limit and tokenisation as x80/lib.c.
        ldx #2
        ldy #0
skip:   lda (cursor),y
        beq done
        cmp #' '
        bne word
        iny
        bra skip
word:   cpx #82
        bcs excess
        tya
        clc
        adc cursor
        sta argv,x
        lda cursor+1
        adc #0
        sta argv+1,x
        inx
        inx
scan:   iny
        lda (cursor),y
        beq done
        cmp #' '
        bne scan
        lda #0
        sta (cursor),y
        iny
        bra skip

; PCC passes the first int in A:X, with remaining arguments pushed
; from right to left, high byte first. Leave a NULL after argv[argc-1].
done:   stz argv,x
        stz argv+1,x
        txa
        lsr a
        tay
        lda argvptr+1
        pha
        lda argvptr
        pha
        tya
        ldx #0
        jsr _main
_exit:
        ldx savedsp             ; also handles exit(status) deep in a call
        txs
        rts
excess: lda #2
        rts
argvptr:.word argv
savedsp:.byte 0
_x80api:.word 0
argv:   .res 84,0
