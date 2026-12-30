; Benchmark the regular BRK 70 allocator from the same C workload.
.export _allocSmall, _freeSmall
_allocSmall:
        stz $9f04
        bra heap
_freeSmall:
        ldy #1
        sty $9f04
heap:   sta $9f10
        stx $9f11
        brk
        .byte 70
        lda $9f1a
        ldx $9f1b
        rts
