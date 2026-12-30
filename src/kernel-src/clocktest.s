; Autotest BRK : time, gettimeofday, sleep, handler et preemption.
.setcpu "65C02"
.segment "CODE"
        jmp start
        .res 3,0
start:  brk
        .byte 13
        cmp #0
        bne bad
        lda $9f83
        beq bad
        brk
        .byte 116
        cmp #0
        bne bad
        lda $9f86
        cmp #16
        bcs bad
        lda #1
        sta $9f04
        brk
        .byte 35
        cmp #0
        bne bad
        lda #14
        sta $9f04
        lda #<handler
        sta $9f80
        lda #>handler
        sta $9f81
        brk
        .byte 48
        cmp #0
        bne bad
        lda #1
        sta $9f04
        brk
        .byte 27
loop:   lda received
        beq loop
        ldx #0
:       lda message,x
        beq done
        phx
        jsr $0300
        plx
        inx
        bra :-
bad:    lda #'?'
        jsr $0300
done:   jmp $0306
handler:sta received
        rts
received:.byte 0
message:.byte "TIME SLEEP SIGALRM OK",10,0
