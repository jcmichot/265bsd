; swap(op, task) uses the cc65 fastcall ABI. The scheduler cannot be
; reentered during I/O. Keep its transfer plan in the PROC overlay,
; outside both the user window and the kernel's text checksum.
.segment "PROC"
.export _swap
.import popa, _pages, _borrowed, _ramSwaps, _diskSwaps, _contextBlocks
.proc _swap
        sta task
        jsr popa
        sta op
        ldx task
        cmp #2
        bne plan
        lda _native,x
        and #72
        cmp #72
        bne plan
        ; Only BRK 81 needs the 2 KiB staging buffer on return.
        lda #8
        ldy $9f02
        cpy #81
        bne :+
        lda #12
:       sta _pages,x
plan:   lda _pages,x
        sta count
        stz index
        lda _mapped,x
        beq :+
        lda count
        sta index
:       stz page
        inx
        cpx _swapLimit
        bcc private
        lda _swapLimit
        cmp #1
        bne :+
        inc                     ; the borrowed slot on a base machine is 1
:       dec
        cmp task
        bne next
        lda _borrowed
        cmp #2
        beq next
        ldx op
        cpx #2
        bne :+
        lda #1
        sta _borrowed
:       cmp #0
        beq next
        stz bank
        lda #$a0
        bra aux
private:
        lda _bankmap,x
        sta bank
        lda #$60
aux:    sta page
next:   inc _contextBlocks
        bne :+
        inc _contextBlocks+1
:       lda index
        cmp count
        bne :+
        lda #15                 ; stack, saved ZP and mailbox
        sta index
:       lda op
        jsr pusha
        lda page
        beq disk
        lda bank
        jsr pusha
        lda index
        asl
        clc
        adc page
        jsr pusha
        jsr pointer
        jsr _auxblock
        bra advance
disk:   lda task
        ; task * 16 is a 16-bit block offset (64 task slots).
        ldy #4
        stz high
:       asl
        rol high
        dey
        bne :-
        ora index
        clc
        adc _swapStart
        pha
        lda high
        adc _swapStart+1
        tax
        pla
        jsr pushax
        jsr pointer
        jsr _io
        cmp #0
        beq diskError
advance:
        inc index
        lda count
        cmp index
        bcs next
        lda page
        beq onDisk
        inc _ramSwaps
        bne ok
        inc _ramSwaps+1
        bra ok
onDisk: inc _diskSwaps
        bne ok
        inc _diskSwaps+1
ok:     lda #1
failed: ldx #0
        rts
diskError:
        ldx $68fb               ; a live AUX guest precludes a shell return
        beq failed
        sei
        lda $03f3
        sta $03f4
        bit $c082               ; re-map the actual RESET vector in ROM
        jmp ($fffc)
pointer:
        lda index
        asl
        ora #$80
        tax
        lda #0
        rts
task:   .byte 0
op:     .byte 0
count:  .byte 0
index:  .byte 0
page:   .byte 0
bank:   .byte 0
high:   .byte 0
.endproc

; Exchange AUX0 between two ready, disk-backed BRK32 tasks. Only a
; supervisor advertising the extended hooks can participate. An intervening
; service, exec, exit or rejected eligibility check invalidates the ticket.
.segment "BSS"
waiting: .res 1
.segment "CODE"
.proc pairDispatch
        pha
        ldx waiting
        stz waiting
        ora _background
        bne reject
        lda _borrowed
        cmp #2                  ; editor owns AUX0, no slot-1 window
        beq reject
        lda $68fb
        cmp #2
        bcc reject
        stx $74
        ldx #<_tasks
        ldy #>_tasks
        lda _pid
        jsr $8506
        bcs reject
        lda $68fb
        asl
        ora _pid
        sta waiting
        eor #1
        cmp $74
        bne reject

        pla
        jmp exchange
reject: pla
        jmp soloDispatch
.segment "PROC"
exchange:
        ; No kernel borrower of AUX0 can run between these two hooks.
        ; The dispatcher still accounts each turn and samples the clock.
        php
        sei
        jsr $8509
        lda #2
        jsr image
        lda _pid
        eor #1
        sta _pid
        lda #1
        jsr image
        jsr $850c
        plp
        lda #1
        rts
image:  jsr pusha
        lda _pid
        jmp _swap               ; live-guest disk errors cannot return
.endproc
