; WIP7, 0.27.39 hybrid kernel only. Reuse the read path's common I/O
; tail after selecting WRITE. A colliding tag owned by another sector
; must survive direct output, especially during alternating cp reads.
.setcpu "65C02"
.segment "DIRECT"
.org $4286
        lda $d8eb,x
        cmp $f933
        bne send
        lda $d8ec,x
        cmp $f934
        bne send
        stz $d8eb,x
        stz $d8ec,x
send:   lda #2
        jmp $4213
fresh:  ldx #1
:       lda $6657,x
        sta $f933,x
        dex
        bpl :-
        bra $4270
.segment "CALL"
.org $45ee
        jsr fresh

; Reserve at most ten full sectors. Never borrow across a free list
; refill. Fall back to a single allocation when either counter would
; borrow. Larger commands start grouping once ten sectors remain.
.segment "CREDIT"
.org $564b
credit=$68b6
count=$f6e9
free=$f887
        lda credit
        beq plan
        dec credit
        rts
plan:   lda $665c
        beq single
        jsr extra
        beq single
        cmp #10
        bcs single
        cmp count
        bcs single
        cmp free
        bcs single
        sta credit
        lda count
        pha
        sec
        sbc credit
        sta count
        lda free
        pha
        sbc credit
        sta free
        jsr $2d15
        tay
        pla
        sta free
        pla
        sta count
        tya
        rts
single: jmp $2d15
.segment "EXTRA"
.org $554b
extra:  lda $6647
        lsr
        dec
        rts
