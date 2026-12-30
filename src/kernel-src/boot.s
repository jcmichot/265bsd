; Bloc zéro, entrée ProDOS à $0801. X = numéro de slot décalé.
.setcpu "65C02"
.segment "CODE"
start:
.byte 1
        sei
        cld
        stx unit
        txa
        lsr
        lsr
        lsr
        lsr
        ora #$c0
        sta entry+2
        sta lookup+2
lookup: lda $c0ff
        sta entry+1
        stz $c000
        stz $c002
        stz $c004
        stz $c008
        bit $c051
        bit $c054
next:   lda #1
        sta $42
        lda unit
        sta $43
        stz $44
        lda dest
        sta $45
        lda block
        sta $46
        lda #4
        sta $47
        jsr entry
        bcs fail
        inc dest
        inc dest
        inc block
        dec count
        bne next
        jmp $1000
fail:   lda #$c5
        sta $0400
        bra fail
; Point d'entrée fixe conservé pour le pilote bloc du noyau.
.res $80-(*-start),0
entry:  jmp $ffff
unit:   .byte 0
dest:   .byte $10
block:  .byte 2
count:  .byte BLOCKS
