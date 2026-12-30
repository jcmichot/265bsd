; Native 65C02 scanner for as. cc65 fastcall returns bytes in A and
; words in A/X. All cursors are synchronized before returning to C.
.setcpu "65C02"
.importzp ptr1, ptr2, tmp1, tmp2, tmp3, tmp4
.import _p, _wordLen, _opCode, _fail
; The 147-byte faralloc directory at $7300 ends before this 48-byte token.
.export _word := $73b0
.export _peek, _eat, _token, _asNumber, _opcodes
.macpack longbranch

.rodata
.include "ops.inc"
badName:     .asciiz "name expected"
longName:    .asciiz "token too long"
badNumber:   .asciiz "number"
noNumber:    .asciiz "number expected"
badLength:   .asciiz "opcode"
badOpcode:   .asciiz "opcode or addressing"

.code
.macro error message
    lda #<message
    ldx #>message
    jmp _fail
.endmacro

; Skip whitespace without changing the operand on a failed eat().
; Comments terminate only at a token boundary, never inside strings.
.proc _peek
    lda _p
    sta ptr1
    lda _p+1
    sta ptr1+1
again:
    lda (ptr1)
    cmp #' '
    beq space
    cmp #9
    beq space
    cmp #13
    beq space
    cmp #';'
    bne done
    lda #0
    sta (ptr1)
done:
    ldx #0
    rts
space:
    inc ptr1
    bne :+
    inc ptr1+1
    inc _p+1
:   lda ptr1
    sta _p
    bra again
.endproc

.proc _eat
    sta tmp1
    jsr _peek
    cmp tmp1
    bne miss
    inc _p
    bne :+
    inc _p+1
:   lda #1
    rts
miss:
    lda #0
    rts
.endproc

; Y bytes consumed at ptr1. No token exceeds 46 characters.
.proc advance
    tya
    clc
    adc ptr1
    sta _p
    lda ptr1+1
    adc #0
    sta _p+1
    rts
.endproc

; Called at statement start after whitespace has already been skipped.
.export _tokenReady
.proc _token
    jsr _peek
    bra begin
::_tokenReady:
    lda _p
    sta ptr1
    lda _p+1
    sta ptr1+1
    lda (ptr1)
begin:
    ldy #0
scan:
    cmp #'0'
    bcc dot
    cmp #'9'+1
    bcc save
    cmp #'_'
    beq save
    ora #$20
    cmp #'a'
    bcc finish
    cmp #'z'+1
    bcs finish
    lda (ptr1),y
save:
    cpy #46
    beq overflow
    sta _word,y
    iny
    lda (ptr1),y
    bra scan
dot:
    cmp #'.'
    beq save
finish:
    cpy #0
    beq empty
    sty _wordLen
    lda #0
    sta _word,y
    jmp advance
overflow:
    error longName
empty:
    error badName
.endproc

; Fold only instruction names. Hash collisions for invalid input must
; always be rejected by the full comparison, including the fourth byte.
.proc _opcodes
    lda _wordLen
    cmp #3
    jcc length
    cmp #5
    jcs length
    lda _word
    ora #$20
    sta tmp1
    lda _word+1
    ora #$20
    sta tmp2
    lda _word+2
    ora #$20
    sta tmp3
    ; The hash includes a length discriminator. Tag bit-family rows
    ; with bit 7 of the third character for the equality check.
    lda tmp2
    asl
    asl
    asl
    clc
    adc tmp2
    eor tmp1
    sta tmp4
    lda tmp3
    asl
    clc
    adc tmp4
    ldy _word+3
    beq lookup
    clc
    adc #6
    pha
    lda tmp3
    ora #$80
    sta tmp3
    tya
    sec
    sbc #'0'
    cmp #8
    bcs badbit
    asl
    asl
    asl
    asl
    tay
    pla
lookup:
    tax
    lda dispatch,x
    tax
    beq invalid
    ; For a fixed second and third letter and length, the hash is
    ; bijective in the first byte (XOR and addition mod 256). Checking
    ; the remaining bytes therefore verifies the entire mnemonic.
    lda second,x
    cmp tmp2
    bne invalid
    lda third,x
    cmp tmp3
    bne invalid
    tya
    ora opcode,x
    sta _opCode
    lda kind,x
    ldx #0
    rts
badbit:
    pla
    bra invalid
length:
    error badLength
invalid:
    error badOpcode
.endproc

; Accumulate an unsigned 16-bit value. Overflow is tested before
; truncation. Y wraps only on long sequences of leading zeroes.
.proc _asNumber
    lda _p
    sta ptr1
    lda _p+1
    sta ptr1+1
    stz ptr2
    stz ptr2+1
    stz tmp4
    ldy #0
    lda (ptr1)
    cmp #'$'
    beq hex
    cmp #'%'
    beq binary
    cmp #'0'
    bne decimal
    iny
    lda (ptr1),y
    cmp #'x'
    beq hex
    dey
decimal:
    lda #10
    bra start
binary:
    lda #2
    bra prefix
hex:
    lda #16
prefix:
    iny
start:
    sta tmp1
next:
    lda (ptr1),y
    cmp #'0'
    jcc done
    cmp #'9'+1
    bcc digit
    ora #$20
    cmp #'a'
    jcc done
    cmp #'f'+1
    jcs done
    sec
    sbc #'a'-10
    bra convert
digit:
    sec
    sbc #'0'
convert:
    cmp tmp1
    jcs overflow
    sta tmp2
    lda #1
    sta tmp4
    lda tmp1
    cmp #16
    beq shift4
    cmp #2
    beq shift1
    ; 6553*10+5 is the largest representable value.
    lda ptr2+1
    cmp #$19
    bcc times10
    bne overflow
    lda ptr2
    cmp #$99
    bcc times10
    bne overflow
    lda tmp2
    cmp #6
    bcs overflow
times10:
    asl ptr2
    rol ptr2+1
    lda ptr2
    ldx ptr2+1
    asl ptr2
    rol ptr2+1
    asl ptr2
    rol ptr2+1
    clc
    adc ptr2
    sta ptr2
    txa
    adc ptr2+1
    sta ptr2+1
    bra add
shift4:
    lda ptr2+1
    and #$f0
    bne overflow
    .repeat 3
        asl ptr2
        rol ptr2+1
    .endrepeat
shift1:
    asl ptr2
    rol ptr2+1
    bcs overflow
add:
    lda ptr2
    clc
    adc tmp2
    sta ptr2
    bcc :+
    inc ptr2+1
:   iny
    jne next
    inc ptr1+1
    jmp next
overflow:
    error badNumber
done:
    lda tmp4
    beq missing
    jsr advance
    lda ptr2
    ldx ptr2+1
    rts
missing:
    error noNumber
.endproc

; Scan for LF in [cursor,limit) without a sentinel outside the buffer.
; For long lines use Y as a 256-byte offset. Preserve cursor on misses.
.import _cursor, _limit
.export _nextLine
.proc _nextLine
    lda _cursor
    sta ptr1
    lda _cursor+1
    sta ptr1+1
    sec
    lda _limit
    sbc ptr1
    sta tmp1
    lda _limit+1
    sbc ptr1+1
    sta tmp2
    ldy #0
    lda tmp2
    beq tail
whole:
    lda (ptr1),y
    cmp #10
    beq found
    iny
    bne whole
    inc ptr1+1
    dec tmp2
    bne whole
tail:
    cpy tmp1
    beq miss
    lda (ptr1),y
    cmp #10
    beq found
    iny
    bra tail
miss:
    lda #0
    tax
    rts
found:
    lda #0
    sta (ptr1),y
    tya
    clc
    adc ptr1
    ldx ptr1+1
    bcc :+
    inx
:   sta _cursor
    stx _cursor+1
    inc _cursor
    bne :+
    inc _cursor+1
:   rts
.endproc

; Compiler labels often end in a consecutive decimal counter. Hash
; that suffix numerically to avoid bouncing between far symbol pages
; for neighbouring labels. Full names are always compared by search65.
.export _wordHash
.proc _wordHash
    ldy _wordLen
digits:
    dey
    lda _word,y
    sec
    sbc #'0'
    cmp #10
    bcs prefix
    cpy #0
    bne digits
    dey
prefix:
    iny
    sty tmp1
    ldx #0
    lda #0
    cpy #0
    beq suffix
loop:
    sta tmp2
    .repeat 5
        asl
    .endrepeat
    clc
    adc tmp2
    clc
    adc _word,x
    inx
    cpx tmp1
    bne loop
    cpx _wordLen
    beq done
suffix:
    sta tmp1
    lda #0
accumulate:
    asl
    sta tmp2
    asl
    asl
    clc
    adc tmp2
    clc
    adc _word,x
    sec
    sbc #'0'
    inx
    cpx _wordLen
    bne accumulate
    clc
    adc tmp1
done:
    ldx #0
    rts
.endproc

; Both passes validate pc and BSS. Only the second stores bytes.
; fill includes the reserved header in sector zero but pc never does.
.import _pass, _pc, _section, _object, _fill, _flushBlock
.export _byte
.rodata
badSize: .asciiz "image size"
badBss:  .asciiz "initialized bss"
.code
.proc _byte
    ldx _pc+1
    cpx #30
    bcc valid
    ldy _object
    beq full
    cpx #$ff
    bne valid
    ldy _pc
    cpy #$ff
    beq full
valid:
    ldx _section
    cpx #2
    beq bss
    inc _pc
    bne :+
    inc _pc+1
:   ldx _pass
    beq done
    ldx _fill
    ldy _fill+1
    bne upper
    sta $7100,x
    bra advanceByte
upper:
    sta $7200,x
advanceByte:
    inc _fill
    bne done
    inc _fill+1
    cpy #1
    beq flush
done:
    rts
flush:
    jmp _flushBlock
full:
    error badSize
bss:
    error badBss
.endproc
