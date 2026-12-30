; Native 65C02 bank call gate. A JSR is followed by two little-endian
; words (target bank, address). The bank and the caller's continuation
; live on the process stack, never in the callee's instruction window.
.setcpu "65C02"
.export mp_call, mp_jump, mp_current
.segment "DATA"
mp_current: .word $ffff
.segment "BSS"
savedA: .res 1
savedX: .res 1
savedY: .res 1
savedP: .res 1
.segment "CODE"
.macro save
        sta savedA
        stx savedX
        sty savedY
        php
        pla
        sta savedP
.endmacro
.macro restore
        lda savedP
        pha
        lda savedA
        ldx savedX
        ldy savedY
        plp
.endmacro
mp_call:
        save
        ldy #1
        bra decode
mp_jump:
        save
        ldy #0
decode:
.ifdef HACK_FAST
        ; The argument list immediately follows JSR. Read it before
        ; changing banks, using a private linker-allocated ZP pointer.
        .segment "ZEROPAGE"
operandPC: .res 2
        .segment "CODE"
        pla
        sta operandPC
        pla
        sta operandPC+1
        tya
        tax
        ldy #1
        .repeat 4,i
        lda (operandPC),y
        sta target+i
        iny
        .endrepeat
        cpx #0
        beq enter
        clc
        lda operandPC
        adc #4
        tax
        lda operandPC+1
        adc #0
        pha
        phx
.else
        ; Read the four bytes before changing the mapping. The resident
        ; operand avoids borrowing a live cc65 zero-page pointer.
        pla
        sta fetch+1
        pla
        sta fetch+2
        ldx #0
read:   inc fetch+1
        bne fetch
        inc fetch+2
fetch:  lda $ffff
        sta target,x
        inx
        cpx #4
        bne read
        tya
        beq enter
        lda fetch+2
        pha
        lda fetch+1
        pha
.endif
pushMapper:
        lda mp_current+1
        pha
        lda mp_current
        pha
pushReturn:
        lda #>(resume-1)
        pha
        lda #<(resume-1)
        pha
enter:  lda target
        ldx target+1
        jsr select
.ifdef DIRECT_COUNT
        lda $9c9f
        beq :+
        restore
        jmp $9b0f
:
.endif
        restore
        jmp (target+2)
resume: save
        pla
        plx
        cpx #$ff
        bne reload
        sta mp_current
        stx mp_current+1
        bra done
reload: jsr select
done:   restore
        rts
select: cmp mp_current
        bne change
        cpx mp_current+1
        beq same
change: sta mp_current
        stx mp_current+1
.ifdef DIRECT_COUNT
        stz $9c9f
        cpx #>DIRECT_COUNT
        bcc fast
        bne mapPreservingArgs
        cmp #<DIRECT_COUNT
        bcs mapPreservingArgs
fast:   jsr $9b12
        ldy $9c9f
        bne same
        bra mapNow
.endif
; A caller can have prepared a syscall or be returning from one.
; Mapping code must never change its argument or result bytes.
mapPreservingArgs:
.ifdef DIRECT_COUNT
        ; A direct call leaves the previous library/data page intact.
        cpx $9cfc
        bne :+
        cmp $9cfb
        beq same
:
.endif
mapNow:
        ldy $9f04
        phy
        ldy $9f05
        phy
        sta $9f04
        stx $9f05
        brk
        .byte 81
        cmp #0
        bne fault
        ply
        sty $9f05
        ply
        sty $9f04
same:   rts
fault:  lda #126
        sta $9f04
        brk
        .byte 60
        brk
        .byte 1
target: .res 4,0

; cc65 emits callax or jmpvec for C function pointers. The linker
; replaces GNU function addresses with $D000 + ordinal. Each callback
; page holds 512 (bank,address) pairs.
.ifdef INDIRECT
.import jmpvec
.ifndef callback_base
.import callback_base, callback_count
.endif
.export mp_vec, mp_ax
mp_vec:
        save
        lda jmpvec+1
        ldx jmpvec+2
        bra indirect
mp_ax:
        save
        lda savedA
        ldx savedX
indirect:
        cpx #$d0
        bcc invalid
        cpx #>($d000+callback_count)
        bcc valid
        bne invalid
        cmp #<($d000+callback_count)
        bcs invalid
valid:
.ifdef WORD_CALLBACKS
        ; Each ordinal indexes two words in the immutable callback table.
        ; Save the second index in BSS so a cold load can reset main S.
        .import table_word
        .segment "BSS"
        nextIndex: .res 2
        .segment "CODE"
        asl
        sta nextIndex
        txa
        and #$0f
        rol
        sta nextIndex+1
        tax
        lda nextIndex
        jsr table_word
        sta target
        stx target+1
        lda nextIndex
        inc
        ldx nextIndex+1
        jsr table_word
        sta target+2
        stx target+3
.else
        sta fetchVector+1
        txa
        sec
        sbc #$d0
        lsr a
        pha
        lda #0
        rol a
        asl fetchVector+1
        rol a
        asl fetchVector+1
        rol a
        ora #$90
        sta fetchVector+2
        pla
        clc
        adc #<callback_base
        ldx #>callback_base
        bcc :+
        inx
:       jsr selectVector
        ldx #3
fetchVector:
        lda $ffff,x
        sta target,x
        dex
        bpl fetchVector
.endif
        lda mp_current+1
        pha
        lda mp_current
        pha
        lda #$ff
        sta mp_current
        sta mp_current+1
        jmp pushReturn
invalid:
        jmp fault
; Preserve the caller's logical bank on the stack while reading the
; vector. The actual mapping must be invalidated before entering code.
selectVector:
        jmp mapPreservingArgs
.endif
