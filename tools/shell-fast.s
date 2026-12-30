.setcpu "65C02"
line = $edc0
; Reuse the retired cards call. Empty input keeps the readline overlay.
.org $2039
        jsr $9936
        lda line
        beq $209f
        jmp $20d2
        nop

; Defer unquoted patterns only in command arguments. The ordinary
; glob path still handles redirects, assignments and legacy executables.
; Inspect the executable, never its name. Reserved startup bytes 3..5
; identify the extended ABI. Older binaries retain the original error.
.org $a924
        jsr $600e               ; original glob prologue
        lda dispatch_arg
        bne lookup
        jmp $ac6c
lookup:
        ldx #0
        cmp #2
        bne start
        ; The pipeline constructor prefixes "pipe " and separates the
        ; two commands with byte 30. Select the current stage.
        ldy #5
        ldx #5
stage:  lda line,y
        beq start
        iny
        cmp #30
        bne stage
        tya
        tax
start:  stx first

scan:   lda line,x
        beq found
        cmp #32
        beq found
        inx
        bne scan
found:  cpx first
        bne resolve
        jmp reject
resolve:
        phx
        pha
        stz line,x
        lda #<line
        clc
        adc first
        ldx #>line
        bcc :+
        inx
:
        jsr $527f               ; findCommand
        sta node
        stx node+1
        pla
        plx
        sta line,x
        lda node
        ora node+1
        beq reject
        jsr $22e3
        ldy #13
        jsr $6026               ; filesystem->read
        lda node
        ldx node+1
        jsr $600e
        lda #19
        ldx #0
        stz $82
        stz $83
        jsr $5c93
        lda #<header
        ldx #>header
        jsr $231a
        ldy #8
        lda ($80),y
        sta $65c2
        iny
        lda ($80),y
        sta $65c3
        lda #3
        jsr $2379
        cmp #3
        bne reject
        lda header
        cmp #'A'
        bne reject
        lda header+1
        cmp #'V'
        bne reject
        lda header+2
        cmp #'W'
        bne :+
        jmp forward
:       cmp #'1'
        bne reject
        ldy #2                 ; glob's original argument, before flattening
        lda ($80),y
        sta $88
        iny
        lda ($80),y
        sta $89
        lda ($88)
        ora #$80
        sta ($88)
        ldx #0
        txa
        ldy #4
        jmp $58f1
reject: jmp $ac6c
first: .byte 0
dispatch_arg: .byte 0


node:   .word 0
header: .res 3, 0
.assert * <= $aa00, error, "SH overflow"

.org $bfb4
        inc dispatch_arg         ; preserve carry for the word pointer
        jsr $bda2
        dec dispatch_arg
        tax
        rts

        ; Preserve A, X and carry, the inputs to the token expander.
        inc dispatch_arg
        inc dispatch_arg
        jsr $a380
        stz dispatch_arg
        tax
        rts
; A forwarding command passes its compact argument tail to execute().
; Resolve the actual consumer before marking any unquoted pattern.
forward:
        ldx first
skip:   lda line,x
        beq bad
        inx
        cmp #32
        bne skip
        lda line,x
        cmp #'-'
        bne target
        lda line+1,x
        cmp #'n'
        bne skip
        inx
        inx
        inx
        bra skip
target:
        jmp start
bad:    jmp reject
.assert * <= $c000, error, "SHX end"
.res $c000-*,0
