; Enregistrer un gestionnaire SIGUSR1 puis céder le CPU en boucle.
; Le gestionnaire marque la réception et revient par RTS. Les appels
; système restent dans la boucle principale, hors du gestionnaire.
.setcpu "65C02"
.segment "CODE"
        lda #30
        sta $9f04
        lda #<handler
        sta $9f80
        lda #>handler
        sta $9f81
        brk
        .byte 48
        cmp #0
        bne end
        ldx #0
:       lda ready,x
        beq loop
        phx
        jsr $0300
        plx
        inx
        bra :-
loop:   jsr $0303
        lda received
        beq loop
        ldx #0
:       lda message,x
        beq end
        phx
        jsr $0300
        plx
        inx
        bra :-
end:    jmp $0306
handler:sta received
        rts
received:.byte 0
ready: .byte "READY",10,0
message:.byte "SIGUSR1 OK",10,0
