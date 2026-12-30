; Native PCC ABI: first argument in AX, later words on the CPU stack.
; ld32 patches the two words below when writing the first payload block.
.setcpu "65C02"
.segment "STARTUP"
        jmp start
floor:  .word 0
        jmp emit                ; $0805
.ifdef HEAP
.import _malloc, _calloc, _realloc, _free, _brk, _sbrk, pushax
.importzp sp
        jmp wrapmalloc             ; $0808
        jmp twoCalloc
        jmp twoRealloc
        jmp wrapfree
        jmp wrapbrk
        jmp wrapsbrk
.else
        .res 18,0
.endif
main:   .word 0                 ; $081a
        jmp puts32              ; $081c, after the ld32 patch fields
; Native overlay(number) returns zero only after all four pages loaded.
; The high byte check prevents wrapping an out-of-range index to zero.
overlay32:
        .assert overlay32 = $081f, lderror, "PCC overlay entry moved"
        cpx #0
        bne bad
        sta $9f04
        brk
        .byte 81
        cmp #0
        bne bad
        ldx #0
        rts
bad:    lda #$ff
        tax
        rts
start:
.ifdef HEAP
        stz sp
        lda #$98
        sta sp+1
.endif
        jsr invoke
.export _leave
_leave: sta $9f04
        brk
        .byte 60
invoke: jmp (main)
; A one-byte write uses the supervisor mailbox, never MAIN page three.
emit:   phx
        phy
        pha
        sta $9f80
        lda #1
        sta $9f04
        sta $9f05
        brk
        .byte 4
        pla
        ply
        plx
        rts
.ifdef HEAP
.export _heapbase
_heapbase:
        lda floor
        ldx floor+1
        rts
; Floating point helpers share the cc65 scratch area. Every entry
; rebuilds the private software stack before the first cc65 call.
resetsp:
        pha
        stz sp
        lda #$98
        sta sp+1
        pla
        rts
wrapmalloc: jsr resetsp
        jmp _malloc
wrapfree: jsr resetsp
        jmp _free
wrapbrk: jsr resetsp
        jmp _brk
wrapsbrk: jsr resetsp
        jmp _sbrk
.macro pair routine
        jsr resetsp
        jsr pushax
        tsx
        lda $0103,x
        pha
        lda $0104,x
        tax
        pla
        jmp routine
.endmacro
twoCalloc: pair _calloc
twoRealloc: pair _realloc
.endif

; Write one mailbox at a time. Advance by the actual byte count so
; a short pipe write never loses the tail. The final LF shares the
; last packet unless the string is an exact multiple of 128 bytes.
.proc puts32
        sta $28
        stx $29
again:  ldy #0
copy:   lda ($28),y
        beq newline
        sta $9f80,y
        iny
        bpl copy
        jsr send
        bcc again
        rts
newline:
        lda #10
        sta $9f80,y
        iny
        jsr send
        bcs done
        cmp $9f05
        bne again
        lda #10
done:   rts
send:   sty $9f05
        lda #1
        sta $9f04
        brk
        .byte 4
        cmp #129
        bcs done
        cmp #1
        bcc error
        pha
        clc
        adc $28
        sta $28
        bcc :+
        inc $29
:       pla
        clc
        rts
error:  sec
        rts
.endproc
