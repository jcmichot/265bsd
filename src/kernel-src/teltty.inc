; Uthernet II socket 3, 2 KiB rings. Accumulate up to 64 bytes in TX
; hardware, commit at line breaks and before polling for input.
netPut: pha
        jsr netAlive
        bne :+
        pla
        rts
:       ldy #$24
        jsr pointer
        clc
        lda addrlo
        adc pending
        sta addrlo
        bcc :+
        inc addrhi
:       lda addrhi
        and #7
        ora #$58
        sta $c085,x
        lda addrlo
        sta $c086,x
        pla
        sta $c087,x
        inc pending
        cmp #10
        beq commit
        lda pending
        cmp #64
        bcs commit
        rts
socket: lda #7
        sta $c085,x
        tya
        sta $c086,x
        rts
pointer:jsr socket
        lda $c087,x
        sta addrhi
        lda $c087,x
        sta addrlo
        rts
netAlive:
        ldy #3
        jsr socket
        lda $c087,x
        cmp #$17
        bne dropTTY
        lda #1
        rts
dropTTY:
        stz _serial
        stz pending
        lda #80
        sta width
        lda #24
        sta height
        lda #0
        rts
commit: lda pending
        beq @done
        ldy #$24
        jsr pointer
        jsr socket
        clc
        lda addrlo
        adc pending
        pha
        lda addrhi
        adc #0
        sta $c087,x
        pla
        sta $c087,x
        stz pending
        ldy #2
        jsr socket
        lda #$18
        sta $c087,x
        ldy #1
        jsr socket
        lda #$20
        sta $c087,x
        stz addrlo
        lda #16
        sta addrhi
@wait:  ldy #2
        jsr socket
        lda $c087,x
        bit #8
        bne dropTTY
        and #16
        bne @done
        dec addrlo
        bne @wait
        dec addrhi
        bne @wait
        bra dropTTY
@done:  rts
netGet:
        jsr commit
        lda _serial
        beq @empty
        jsr netAlive
        beq @empty
        ldy #$26
        jsr pointer
        lda addrlo
        ora addrhi
        beq @empty
        ldy #$28
        jsr pointer
        lda addrhi
        and #7
        ora #$78
        sta $c085,x
        lda addrlo
        sta $c086,x
        lda $c087,x
        pha
        inc addrlo
        bne :+
        inc addrhi
:       jsr socket
        lda addrhi
        sta $c087,x
        lda addrlo
        sta $c087,x
        ldy #1
        jsr socket
        lda #$40
        sta $c087,x
        pla
        ldy iac
        bne parseIAC
        cmp #255
        beq @iac
        and #127
        rts
@iac:   inc iac
@empty: lda #0
        rts
; IAC state 1 command, 2 option, 3..4 subnegotiation. Never deliver
; negotiation payload to the command interpreter.
parseIAC:
        cpy #1
        bne @option
        cmp #250
        bne :+
        lda #3
        sta iac
        bra @empty
:       cmp #251
        bcc @reset
        cmp #255
        beq @reset
        sta origin
        inc iac
        bra @empty
@option:cpy #2
        bne @sub
        sta origin+1
        lda origin
        cmp #252
        beq @reset
        cmp #254
        beq @reset
        lda #255
        jsr netPut
        lda origin
        cmp #253
        bne @will
        lda origin+1
        cmp #3
        beq @yes
        cmp #1
        beq @yes
        lda #252
        bra @reply
@yes:   lda #251
        bra @reply
@will:  lda origin+1
        cmp #31
        beq @accept
        cmp #3
        bne :+
@accept:lda #253
        bra @reply
:       lda #254
@reply: jsr netPut
        lda origin+1
        jsr netPut
        bra @reset
@sub:   jmp subopt
@reset: stz iac
@empty: lda #0
        rts

; NAWS: SB 31 0 columns 0 rows IAC SE. Ignore malformed and unknown
; options through the end marker. Publish the pair only after SE.
subopt: cpy #3
        bne @body
        cmp #31
        bne @ignore
        lda #5
        sta iac
        bra @empty
@body:  cpy #4
        beq @end
        cpy #11
        bne :+
        cmp #240
        bne @discard
        lda origin
        sta width
        lda origin+1
        sta height
        stz iac
        jmp @empty
:       cpy #10
        bcs @ignore
        cmp #255
        beq @ignore
        cpy #6
        beq @width
        cpy #8
        beq @height
        cpy #9
        beq @ignore
        cmp #0
        bne @discard
        bra @next
@width: cmp #40
        bcc @discard
        cmp #133
        bcs @discard
        sta origin
        bra @next
@height:cmp #12
        bcc @discard
        cmp #61
        bcs @discard
        sta origin+1
@next:  inc iac
        bra @empty
@ignore:cmp #255
        bne @discard
        cpy #9
        bne :+
        lda #11
        sta iac
        bra @empty
:       lda #4
        sta iac
        bra @empty
@end:   cmp #240
        bne @discard
        stz iac
        bra @empty
@discard:
        lda #10
        sta iac
@empty: lda #0
        rts
