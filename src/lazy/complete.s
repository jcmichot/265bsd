; READLINE has already scanned the prefix. Replace only this component.
; Frame offsets: 2 auto separator, 3 extra bytes, 5 length, 6 point.
; TOKEN is free after the scan. Use it to preserve the rest of the line.
.setcpu "65C02"
.org $8bf1
line=$edc0
tail=$a000
common=$a100
matches=$a140
length=$a141
prefix=$a142
directory=$a143
        ldy #2
        sta ($80),y
        ldy #6
        lda ($80),y
        tax
        lda matches
        cmp #1
        bne ambiguous
        ; Leave separators, path suffixes and following arguments alone.
scan:   lda line,x
        beq suffix
        ldy #6
test:   cmp separators,y
        beq suffix
        dey
        bpl test
        inx
        bra scan
ambiguous:
        ; Consume only bytes already matching the common extension.
        ldy prefix
match:  cpy length
        beq suffix
        lda line,x
        cmp common,y
        bne suffix
        iny
        inx
        bra match
suffix: ldy #0
save:   lda line,x
        sta tail,y
        beq check
        iny
        inx
        bra save
check:  tya
        clc
        ldy #2
        adc ($80),y
        iny
        adc ($80),y
        bcs cancel
        ldy #6
        adc ($80),y
        bcs cancel
        cmp #156
        bcc fits
cancel: jmp $8cc3
fits:   lda ($80),y
        tax
        ldy prefix
copy:   cpy length
        beq separator
        lda common,y
        sta line,x
        inx
        iny
        bra copy
separator:
        ldy #2
        lda ($80),y
        beq done
        lda directory
        beq space
        lda #'/'
        bra put
space:  lda #' '
put:    sta line,x
        inx
done:   txa
        ldy #6
        sta ($80),y
        ldy #0
restore:
        lda tail,y
        sta line,x
        beq cancel
        iny
        inx
        bra restore
separators: .byte " |;&<>/"
.res $8cc3-*, $ea
.org $93a8
; Show the character under the cursor in inverse video. Uppercase
; letters use the low character bank on the enhanced Apple IIe.
        jmp $97d0
        nop
.org $97d0
        tax
        lda line,x
        cmp #$40
        bcc draw
        cmp #$60
        bcs draw
        and #$3f
draw:   jmp $93ae
