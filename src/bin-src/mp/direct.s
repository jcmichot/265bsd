; Native 65C02 code runs in RAMWorks, ALTZP off. The process owns the
; auxiliary stack and data. Main ZP $40..$57 is scratch between gates.
; Every code bank and the data bank carry this page at the same address.
.segment "DIRECT"
direct_base:
        jmp memory
        jmp leave_code
        jmp single
        jmp far_call
        jmp short_op
        jmp start_code
        jmp lookup
        jmp vector
.macro snapshot
        sta $40
        stx $41
        sty $42
        php
        pla
        sta $43
.endmacro
.macro recover
        lda $43
        pha
        lda $40
        ldx $41
        ldy $42
        plp
.endmacro
; Read a selector from the supervisor's lazy page directory.
lookup: stz $c002
        tay
        cpx #0
        bne :+
        lda $8800,y
        bra found_bank
:       lda $8900,y
found_bank:
        stz $c003
        sta $9c9f
        tya
        rts
; Only a continuation and a maximum of seven inline bytes cross banks.
; Preserve flags before changing the operand count. Keep X live until
; we know the operation is a call. No extra JSR for register capture.
single: php
        sty $42
        ldy #1
        bra unpack
short_op:
        php
        sty $42
        ldy #2
        bra unpack
memory: php
        sty $42
        ldy #3
        bra unpack
far_call:
        php
        sty $42
        ldy #7
        bra unpack
 ; Leaf operations never enter the kernel or another module. Keep
 ; the caller PC on the main stack and switch only the active ZP/stack.
 ; The vector JSR contributes its own return address (slot plus two).
vector: sta $40
        php
        ; Main stack remains selected while switching to the data
        ; bank. Patch the leaf JSR directly from the vector return PC.
        lda $4f
        sta $c073
        pla
        sta $43
        pla
.ifdef HACK_VECTORS
        ; Code-bank JSR slots precede the corresponding data-bank
        ; entries by two bytes. The stacked low byte is already exact.
        .assert vector-direct_base = $4c, error, "update Hack vector dispatch"
.else
        dec a
        dec a
.endif
        sta leaf+1
        pla
        lda $43
        pha
        lda $40
        plp
        stz $c009
leaf:   jsr $9cff
        stz $c008
        php
        sta $40
        lda $9c9f
        sta $c073
        lda $40
        plp
        rts
unpack: sta $40
        pla
        sta $43
        pla
        sta $44
        pla
        sta $45
        sty $46
        ; NOP padding for one- and two-byte operations.
        cpy #3
 .ifdef HACK_VECTORS
        ; Decode memory operands once, without the indexed store loop.
        ; Preserve the original loop for the seven-byte bank call.
        bcc small
        bne copyop
        lda ($44),y
        sta $52
        dey
second: lda ($44),y
        sta $51
        dey
first:  lda ($44),y
        tay                     ; carry opcode across the selector write
        bra switch
small:  lda #$ea
        sta $52
        cpy #2
        beq second
        sta $51
        bra first
.else
        bcs copyop
        lda #$ea
        sta $52
        sta $51
.endif
copyop: lda ($44),y
        sta $4f,y
        dey
        bne copyop
.ifdef HACK_VECTORS
        ldy $50                 ; seven-byte call also needs its opcode in ZP
.endif
switch: lda $4f
        sta $c073
        lda $44
        sec
        adc $46
        sta $44
        bcc :+
        inc $45
:       ; Dispatch before writing any patch area. Vector calls already
        ; have an address in $51/$52 and need no instruction copy.
.ifdef HACK_VECTORS
        tya
.else
        lda $50
.endif
        ; Fall through to the common path within the same page.
        cmp #$20
        beq enter_call
        sta execute
        lda $51
        sta execute+1
        lda $52
        sta execute+2
        lda $43
        pha
        lda $40
        ldy $42
        plp
        stz $c009
execute:.res 3,$ea
        stz $c008
        ; A single instruction cannot change the active code bank.
        ; Preserve X and Y in place and avoid a selector round trip.
        sta $40
        php
        lda $9c9f
        sta $c073
        lda $40
        plp
        jmp ($44)
enter_call:
        stx $41
        ; Nested and recursive calls own their continuation on the
        ; process stack. A tail transfer must not grow that stack.
        ldx $46
        cpx #7
        bne call
        lda $51
        cmp #<mp_jump
        ; Seven-byte transfers target only mp_call or mp_jump.
        .assert <mp_jump <> <mp_call, error, "ambiguous MP1 transfer"
        beq banked
call:   ; Keep the extra direct PC in a parallel stack indexed by
        ; the hardware stack pointer. The following JSR reserves two
        ; distinct slots even if a nested call uses the same relay.
        tsx
        lda $44
        sta $7aff,x
        lda $45
        sta $7b00,x
        ldx $46
        cpx #7
        beq banked
        lda $51
        sta resident+1
        lda $52
        sta resident+2
        jsr restore_direct
        stz $c009
resident: jsr $ffff
        bra returned
banked: ldx #6
:       lda $50,x
        sta longcall,x
        dex
        bpl :-
        jsr restore_direct
        stz $c009
longcall: .res 7,$ea
returned:
        stz $c008
        jsr capture_direct
        tsx
        lda $7aff,x
        sta $44
        lda $7b00,x
        sta $45
        bra go
start_code:
        stz $c008
        jsr capture_direct
        lda target+2
        sta $44
        lda target+3
        sta $45
go:     stz $c002
        lda $9af0
        sta $4f
        stz $c003
        lda $9c9f
        sta $c073
.ifdef HACK_VECTORS
        jsr restore_direct
.else
        recover
.endif
        jmp ($44)
leave_code:
        sta $40
        php
        lda $4f
        sta $c073
        lda $40
        plp
        stz $c009
        rts
capture_direct:
        snapshot
        rts
.ifdef HACK_VECTORS
restore_direct = $9af4        ; mirrored Hack bridge tail
.else
restore_direct:
        recover
        rts
.endif
; The parser reads a little-endian word. Main stack and ZP stay
; selected across the two RAMWorks writes. X holds the return bank.
.export direct_word
direct_word:
        sta $c073
        lda ($54),y
        pha
        lda ($54)
        stx $c073
        plx
        rts
.ifdef HACK_VECTORS
        .assert *-direct_base <= $19e, error, "Hack vector overlap"
.endif
.res $1a0-(*-direct_base),0
