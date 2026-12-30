; Only a *complete* zero scan authorizes elision. The map is part of
; the MAIN supervisor, hence saved with its owner on every context swap.
; Disk offsets never move. Neither the system nor an overlay can be
; sparse. BRK 81 can therefore populate the overlay extent independently.
hole:       .res $88,0             ; indexed by the even page number
guest:      .byte 0
handoff:    .byte 0

; Carry set means that no disk operation is required. During a peer
; switch MAIN $9900 is scratch space. It records which blocks
; of the outgoing guest are already zero in live AUX0.
skipBlock:
        lda guest
        beq dense
        ldx address
        cpx #$88
        bcs dense
        stz $70
        stx $71
        lda action
        cmp #2
        bne restoreBlock
        stz hole,x
        jsr pageUsed
        bne dense
        inc $71
        jsr pageUsed
        bne dense
        inc hole,x
        sec
        rts
restoreBlock:
        lda hole,x
        beq dense
        lda handoff
        beq fill
        lda $9900,x
        bne empty
fill:   jsr clearPage
        inc $71
        jsr clearPage
empty:  sec
        rts
dense:  clc
        rts
