; BOOTi charge exclusivement le bloc zéro. Le disque V7 est indépendant.
; Un accès à $02FF notifie Lua. Sans réponse aucune écriture ne part en ROM.
.setcpu "65C02"
.segment "CODE"
start:  .byte 1
        sei
        cld
        stz $c000
        stz $c002
        stz $c004
        stz $c008
        bit $c051
        bit $c054
        lda #$cc               ; L : attente du pilote Lua
        sta $400
        lda #$70
        sta unit
        sta $43
        stz $42
        stz $47
        stz $44
wait:   jsr entry
        bcs wait
        lda #1
        sta $42
        lda #4
        sta $47
        lda #2
        sta $46
        lda #$10
        sta $45
load:   jsr entry
        bcs fail
        inc $45
        inc $45
        inc $46
        dec count
        bne load
        jmp $1000
fail:   lda #$c5
        sta $400
        bra fail
.res $80-(*-start),0
entry:  jmp transfer
unit:   .byte $70
        .byte 0,0
count:  .byte BLOCKS
transfer:
        lda #$28
        sta $02fe
        lda #$b6
        sta $02ff
        lda $02fe
        cmp #1                ; succès si A=0, sinon erreur et carry
        rts
.res $a0-(*-start),0
        .byte "BSD6"
