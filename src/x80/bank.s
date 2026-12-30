; Native bank entry at $8000. Only the resident part is writable state.
; A trampoline is JSR gate, first block, block count, address.
; Swap the caller's return PC in place so stacked arguments keep their ABI.
.setcpu "65C02"
.segment "CODE"
        jmp start
        jmp gate
entry:  .word 0
current:.byte $ff
depth:  .byte 0
saveA:  .byte 0
saveX:  .byte 0
target: .word 0
left:   .byte 0
index:  .byte 0
maps:   .res 16,0              ; $8010 physical bank per group of eight blocks
; Preserve the loader ABI at $80a0..$80ad. Place the literal buffers
; in the fixed 128-byte gap so the shadow stack can grow independently.
helperName: .res 16,0
prefix: .res 96,0
suffix: .res 16,0
.ifdef PARSER
FRAMES = 32
.else
FRAMES = 63                     ; depth is an unsigned byte offset
.endif
extent: .byte 0
initial:.byte 0
osword: .word 0
        jmp indirect
        jmp capture
        jmp unwind
scratch:.byte 0
api:    .word 0
argv:   .res 32,0
start:  sta api
        stx api+1
        tsx
        stx initial
        lda osword+1
        beq ordinary
        ; A pass receives the original Xapi pointer and two arguments.
        sta $71
        lda osword
        sta $70
        lda api
        sta ($70)
        sta $72
        ldy #1
        lda api+1
        sta ($70),y
        sta $73
        ldy #12
:       lda ($72),y
        sta argv-12,y
        iny
        cpy #16
        bne :-
        lda argv+2
        sta $70
        lda argv+3
        sta $71
        ; Accept up to 15 arguments including compiler flags. Words are
        ; already expanded by the shell. Keep pointers in resident RAM.
        ldy #0
        ldx #2
nextArg:
        lda ($70),y
        beq argumentsReady
        cmp #' '
        bne saveArg
        lda #0
        sta ($70),y
        iny
        bne nextArg
invalid:lda #1
        ldx #0
        rts
saveArg:
        cpx #32
        bcs invalid
        tya
        clc
        adc $70
        sta argv,x
        lda $71
        adc #0
        sta argv+1,x
        inx
        inx
scanArg:
        iny
        beq invalid
        lda ($70),y
        beq argumentsReady
        cmp #' '
        bne scanArg
        bra nextArg
argumentsReady:
        lda #>argv
        pha
        lda #<argv
        pha
        txa
        lsr
        ldx #0
        jsr invoke
        ply
        ply
        rts
ordinary:
        lda #0
        tax
        jsr invoke
        lda #0
        tax
        rts
invoke: jmp (entry)
gate:   sta saveA
        stx saveX
        pla
        sta $70
        pla
        sta $71
        ldx depth
        cpx #(FRAMES*4)
        bcc room
        jmp abort
room:   pla
        sta frame,x
        pla
        sta frame+1,x
        lda current
        sta frame+2,x
        lda extent
        sta frame+3,x
        txa
        clc
        adc #4
        sta depth
        lda #>(restore-1)
        pha
        lda #<(restore-1)
        pha
        ldy #4
        lda ($70),y
        sta target+1
        dey
        lda ($70),y
        sta target
        dey
        lda ($70),y
        bit #192
        beq plain
        jsr strings
plain:
.ifndef PARSER
        bit #32
        beq normal
        tsx
        cpx #180
        bcs normal
        jmp spill
.endif
normal: and #31
        sta extent
        ldy #1
        lda ($70),y
dispatch:
        jsr switch
        lda saveA
        ldx saveX
        jmp (target)
restore:
        sta saveA
        stx saveX
.ifndef PARSER
        ldx level
        beq resumed
        lda depth
        cmp marks-1,x
        bne resumed
        jsr reloadStack
        ply
        ply
.endif
resumed:
        lda depth
        sec
        sbc #4
        sta depth
        tax
        lda frame+1,x
        pha
        lda frame,x
        pha
        lda frame+3,x
        sta extent
        lda frame+2,x
        jsr switch
        lda saveA
        ldx saveX
        rts
; $d040 is the kernel's two-page RAMRD copy routine in the Language Card.
; The kernel expects X=3 (RAMRD) or X=5 (RAMWRT) on each call.
; The copy loop consumes X, including between consecutive blocks.
; Mask interrupts only while the auxiliary bank is actually selected.
switch: cmp current
        beq done
        sta current
        cmp #$ff
        beq done
        sta index
        jsr preserve
        lda extent
        sta left
        stz $70
        stz $72
        lda #$90
        sta $73
        lda #1
        sta $74
block:  lda index
        and #7
        asl
        ora #$10
        sta $71
        lda index
        lsr
        lsr
        lsr
        tax
        lda maps,x
        php
        sei
        sta $c073
        lda $74
        asl
        inc
        tax
        jsr $d040
        stz $c073
        plp
        inc index
        dec left
        bne block
done:   rts

; setjmp saves SP/PC, logical bank, page count and shadow-stack depth.
capture:
        sta $28
        stx $29
        tsx
        txa
        sta ($28)
        ldy #1
        lda $101,x
        sta ($28),y
        iny
        lda $102,x
        sta ($28),y
        iny
        lda current
        sta ($28),y
        iny
        lda extent
        sta ($28),y
        iny
        lda depth
        sta ($28),y
        lda #0
        tax
        rts
unwind: sta $28
        stx $29
        tsx
        lda $103,x
        sta saveA
        lda $104,x
        sta saveX
        ora saveA
        bne :+
        inc saveA
:
.ifndef PARSER
        lda level
        beq :+
        lda #1
        sta level
        jsr reloadStack
:
.endif
        ldy #5
        lda ($28),y
        sta depth
        dey
        lda ($28),y
        sta extent
        dey
        lda ($28),y
        jsr switch
        lda ($28)
        tax
        txs
        ldy #1
        lda ($28),y
        sta $101,x
        iny
        lda ($28),y
        sta $102,x
        lda saveA
        ldx saveX
        rts

; PCC passes the first argument in AX, and all others as stack words.
; cc65 takes the final argument in AX and removes the packed arguments
; from its software stack. Single-word calls require no conversion.
.macro match offset, destination
.local miss
        ldy #offset
        lda ($70),y
        cmp $28
        bne miss
        iny
        lda ($70),y
        cmp $29
        bne miss
        jmp destination
miss:
.endmacro
.macro reserve bytes
        sec
        lda $80
        sbc #bytes
        sta $80
        bcs :+
        dec $81
:
.endmacro
indirect:
        sta saveA
        stx saveX
        lda api
        sta $70
        lda api+1
        sta $71
        tsx
        match 78,auxiliary
        match 8,saveFile
        ldy #0
        lda ($70),y
        pha
        iny
        lda ($70),y
        sta $71
        pla
        sta $70
        lda ($70)
        pha
        lda ($70),y
        sta $71
        pla
        sta $70
        match 12,transfer
.ifndef PARSER
        match 8,fileSize
        match 14,writeAt
.else
        match 14,transfer
.endif
        match 6,unlinkFile
        lda saveA
        ldx saveX
        jmp ($28)
.ifndef PARSER
 ; The generator appends with write(ino,size(ino),page,n). PCC passes
 ; the low word on page one. Keep the high word from cc65's sreg until
 ; the corresponding write. All other transfers use narrow offsets.
sizeIno:.word 0
sizeHi: .word 0
fileSize:
        lda saveA
        ldx saveX
        sta sizeIno
        stx sizeIno+1
        jsr invokeSize
        ldy $82
        sty sizeHi
        ldy $83
        sty sizeHi+1
        rts
invokeSize:
        jmp ($28)
writeAt:
        lda saveA
        cmp sizeIno
        bne transfer
        lda saveX
        cmp sizeIno+1
        bne transfer
        bra wideTransfer
.endif
auxiliary:
        reserve 3
        lda $105,x
        sta ($80)
        ldy #1
        lda $103,x
        sta ($80),y
        iny
        lda saveA
        sta ($80),y
        bra last
saveFile:
        reserve 6
        lda $105,x
        sta ($80)
        ldy #1
        lda $106,x
        sta ($80),y
        iny
        lda $103,x
        sta ($80),y
        iny
        lda $104,x
        sta ($80),y
        iny
        bra first
transfer:
.ifndef PARSER
        stz sizeHi
        stz sizeHi+1
wideTransfer:
        stz sizeIno
        stz sizeIno+1
.endif
        reserve 8
        lda $105,x
        sta ($80)
        ldy #1
        lda $106,x
        sta ($80),y
        iny
        lda $103,x
        sta ($80),y
        iny
        lda $104,x
        sta ($80),y
.ifdef PARSER
        lda #0
.else
        lda sizeHi
.endif
        iny
        sta ($80),y
        iny
.ifndef PARSER
        lda sizeHi+1
.endif
        sta ($80),y
        iny
first:  lda saveA
        sta ($80),y
        iny
        lda saveX
        sta ($80),y
last:   lda $107,x
        pha
        lda $108,x
        tax
        pla
        jmp ($28)
unlinkFile:
        reserve 2
        lda saveA
        sta ($80)
        ldy #1
        lda saveX
        sta ($80),y
        lda $103,x
        ldx #0
        jmp ($28)

; The scanner keeps two contiguous source pages at $bc00. Only a
; transition across the 22-block boundary can alias that window.
overlap:.byte 0
preserve:
        lda osword+1
        beq return
        lda extent
        cmp #23
        lda #0
        rol
        cmp overlap
        beq return
        sta overlap
        inc
        sta $74
        ldx #$bc
        ldy #$14
        cmp #2
        beq store
        ldx #$14
        ldy #$bc
store:  stx $71
        sty $73
        stz $70
        stz $72
        php
        sei
        lda scratch
        sta $c073
        lda $74
        asl
        inc
        tax
        jsr $d040
        lda $74
        asl
        inc
        tax
        jsr $d040
        stz $c073
        plp
return: rts

; Copy short literals before replacing their defining module. The
; prefix and suffix are consumed synchronously by the resident mirror.
frame:  .res FRAMES*4,0       ; PC, first page, page count
strings:
        pha
        ldx saveX
        cpx #$90
        bcc third
        cpx #$c0
        bcs third
        stx $73
        lda saveA
        sta $72
        ldy #0
        ; helper emits several literals through emit65. Its own name
        ; must survive each nested call until the second use.
        pla
        pha
        bmi literal
:       lda ($72),y
        sta helperName,y
        beq :+
        iny
        cpy #16
        bne :-
        bra overflow
:       lda #<helperName
        sta saveA
        lda #>helperName
        sta saveX
        bra copied
literal:
:       lda ($72),y
        sta prefix,y
        beq :+
        iny
        cpy #96
        bne :-
        bra overflow
:       lda #<prefix
        sta saveA
        lda #>prefix
        sta saveX
third:  pla
        pha
        bpl copied
        and #64
        beq copied
        ; JSR strings and PHA have added three bytes above the
        ; gate's substitute return PC. The last argument starts at +8.
        tsx
        lda $109,x
        cmp #$90
        bcc copied
        cmp #$c0
        bcs copied
        sta $73
        lda $108,x
        sta $72
        ldy #0
:       lda ($72),y
        sta suffix,y
        beq :+
        iny
        cpy #16
        bne :-
overflow:
        jmp abort
:       lda #<suffix
        sta $108,x
        lda #>suffix
        sta $109,x
copied: pla
        rts

; _gen takes a scalar in AX. Its recursive calls therefore have no
; pointers into the suspended caller stack. At a low watermark, snapshot
; page one into bank 1 ($1800..$3fff). The second page is padding.
.ifdef PARSER
; The extended parser contains no recursive generator. Its smaller
; runtime leaves room for shared lexical tables and function names.
abort:  ldx initial
        txs
        lda #1
        ldx #0
        rts
.else
level:  .byte 0
slots:  .res 20,0
marks:  .res 20,0
spill:  and #31
        sta extent
        ldy #1
        lda ($70),y
        sta pending
        ldy level
        cpy #20
        bcs abort
        txa
        sta slots,y
        lda depth
        sta marks,y
        tya
        asl
        adc #$18
        sta $73
        lda #1
        sta $71
        inc
        sta $74
        jsr stackCopy
        ; The temporary stack must also carry up to two scalar words
        ; after AX. Preserve the order expected immediately above RTS.
        ldy level
        ldx slots,y
        lda $103,x
        sta $1ee
        lda $104,x
        sta $1ef
        lda $105,x
        sta $1f0
        lda $106,x
        sta $1f1
        inc level
        ldx #$ed
        txs
        lda #>(restore-1)
        pha
        lda #<(restore-1)
        pha
        lda pending
        jmp dispatch
pending:.byte 0
abort:  lda level
        beq :+
        lda #1
        sta level
        jsr reloadStack
:       ldx initial
        txs
        lda #1
        ldx #0
        rts
stackCopy:
        stz $70
        stz $72
        php
        sei
        lda scratch
        sta $c073
        lda $74
        asl
        inc
        tax
        jsr $d040
        stz $c073
        plp
        rts
; Read through the overlay, never into a live JSR return address.
; Move the saved upper stack into place with interrupts disabled.
reloadStack:
        dec level
        lda level
        asl
        adc #$18
        sta $71
        lda #$90
        sta $73
        lda #1
        sta $74
        jsr stackCopy
        lda #$fe
        sta current
        pla
        sta resumePC
        pla
        sta resumePC+1
        inc resumePC
        bne :+
        inc resumePC+1
:       ldx level
        lda slots,x
        tax
        inx
        php
        pla
        sta flags
        sei
:       lda $9000,x
        sta $100,x
        inx
        bne :-
        ldx level
        lda slots,x
        tax
        txs
        lda flags
        pha
        plp
        jmp (resumePC)
resumePC:.word 0
flags:  .byte 0
.endif
