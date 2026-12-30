; Native PCC foreground stdin. X80's shell stages pipes in a 768-byte
; buffer. For longer pipes, the first 256 bytes stay in RAM and the
; remaining 512-byte blocks are read back into that buffer (pipeBlock).
.setcpu "65C02"
.export _getchar
.import _x80api

api     = $28
ptr     = $2a
sp      = $80                ; cc65 software stack, shared with the kernel
input   = 16                 ; Xapi offsets from x80/abi.h
length  = 18
block   = 26
swap    = 34
refresh = 74
getkey  = 76

_getchar:
        lda ready
        beq first
next:   lda remain
        ora remain+1
        beq eof
        lda count
        ora count+1
        bne take
        jsr refill
        beq eof
take:   lda cursor
        sta ptr
        lda cursor+1
        sta ptr+1
        inc cursor
        bne :+
        inc cursor+1
:       lda remain
        bne :+
        dec remain+1
:       dec remain
        lda count
        bne :+
        dec count+1
:       dec count
        ldx #0
        lda (ptr)
        rts
eof:    lda #$ff
        tax
        rts

first:  lda _x80api
        sta api
        lda _x80api+1
        sta api+1
        ldy #input
        jsr field
        sta cursor
        stx cursor+1
        ora cursor+1
        bne pipe
        ldy #refresh
        jsr invoke
        ldy #getkey
        jsr invoke
        cmp #4
        beq eof
        cmp #3
        beq eof
        cmp #13
        bne :+
        lda #10
:       ldx #0
        rts

pipe:   inc ready
        ldy #length
        jsr field
        sta remain
        stx remain+1
        sta count
        stx count+1
        cpx #3
        bcc direct
        bne spool
        cmp #0
        bne spool
direct: jmp next

; The spool locations are shared with kernel-src/kernel.c and x80/more.c.
spool:  stz count
        lda #1
        sta count+1
        lda cursor+1
        inc a
        sta page
        ldy #block
        lda (api),y
        sta ioblock
        iny
        lda (api),y
        sta ioblock+1
        ldy #swap
        jsr field
        ldy cursor+1
        cpy #$0a
        beq primary
        clc
        adc #159
        bra save
primary:clc
        adc #64
save:   sta sector
        txa
        adc #0
        sta sector+1
        jmp next

; Dereference a pointer to a word in the API, returning the word in AX.
field:  jsr function
        ldy #1
        lda (ptr),y
        tax
        lda (ptr)
        rts
function:
        lda (api),y
        sta ptr
        iny
        lda (api),y
        sta ptr+1
        rts
invoke: jsr function
        jmp (ptr)

; Call cc65 block(1, sector, page). AX carries the destination address.
; The callee pops the other three bytes from the software stack.
refill: sec
        lda sp
        sbc #3
        sta sp
        bcs :+
        dec sp+1
:       lda sector
        sta (sp)
        ldy #1
        lda sector+1
        sta (sp),y
        iny
        lda #1
        sta (sp),y
        jsr read
        cmp #0
        bne success
        stz remain
        stz remain+1
        rts
success:
        inc sector
        bne :+
        inc sector+1
:       stz cursor
        lda page
        sta cursor+1
        lda #2
        sta count+1
        rts
read:   lda #0
        ldx page
        jmp (ioblock)

ready:  .byte 0
cursor: .word 0
remain: .word 0
count:  .word 0
sector: .word 0
page:   .byte 0
ioblock:.word 0
