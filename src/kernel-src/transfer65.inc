; cc65 fastcall. The final pointer is in AX. Remaining arguments on
; the software stack are in reverse order. Keep the public ABI intact.
.segment "CODE"
.import _counters, incsp3, _background, _paging
.importzp sp
.export _auxblock, _blockCommand

; Record the operation at offset X in Metrics. The four counters at
; offsets 0,4,12,16 are shared with sysctl, systat and the profiler.
.proc countIO
        inc _counters,x
        bne done
        inc _counters+1,x
        bne done
        inc _counters+2,x
        bne done
        inc _counters+3,x
done:   rts
.endproc

; blockCommand(op,block,pointer). The caller handles write protection,
; readback, DMA alignment and error logging, exactly as for AUX I/O.
.proc _blockCommand
        sta $44
        stx $45
        lda (sp)
        sta $46
        ldy #1
        lda (sp),y
        sta $47
        iny
        lda (sp),y
        sta $42
        ldx #0
        cmp #1
        beq :+
        ldx #4
:       jsr countIO
        jsr incsp3
        jmp _disk
.endproc

; auxblock(op,bank,page,pointer). Set up both pointers once. _moveblock
; retains the special AUX0 callback path used by the Applesoft VFS.
.proc _auxblock
        ldy #2
        pha
        lda (sp),y
        sta $74
        cmp #1
        bne write
        pla
        sta $72
        stx $73
        stz $70
        lda (sp)
        sta $71
        ldx #12
        bra count
write:  pla
        sta $70
        stx $71
        stz $72
        lda (sp)
        sta $73
        ldx #16
count:  jsr countIO
        ldy #1
        lda (sp),y
        pha
        asl
        tax
        inc _counters+52,x
        bne :+
        inc _counters+53,x
:       jsr incsp3
        pla
        jmp _moveblock
.endproc

; A nonblocking foreground call may stay resident. Check keyboard state
; here so pending interrupt/stop keys always return to groupSignal.
.export _standalone, _keepGuest
.proc _standalone
        ora _pid
        ora _background
        ora _tasks+39
        bne no
        lda $c000
        cmp #$83
        beq no
        cmp #$9a
        beq no
        lda #1
        rts
no:     lda #0
        rts
.endproc

; Defer a spill only for immediate redispatch. A direct, unpaged
; local console write touches text pages below $0800. A file, pipe,
; capture, serial port, signal or failed stack check requires AUX0
; back in system mode. A base machine has exactly four task slots.
.segment "PROC"
_keepGuest = pairDispatch
.proc soloDispatch
        ora $7080               ; alarm deadline of task zero
        ora $7081
        ora _tasks+78
        ora _tasks+117
        jsr _standalone
        beq park
        lda $9f02
        beq keep
        cmp #2
        bne :+
        ldx $68fb
        cpx #2
        bcc park
        ; Leave the regular fork service, PID and descriptor logic intact.
        ; Slot zero is always disk-backed when running this hook.
        php
        sei
        jsr $850f
        plp
        lda #0
        rts
:       cmp #91
        bne :+
        ; BRK32 child reservation checks the lease table in MAIN.
        ; On 128 KiB no RAMWorks map or AUX filesystem is consulted.
        lda $9f04
        cmp #10
        bne park
        lda $9f05
        cmp #35
        beq keep
        bra park
:       cmp #4
        bne park
        lda $9f04
        cmp #1
        bne park
        lda _tasks+5            ; tasks[0].fd[1] == OUTPUT
        cmp #2
        bne park
        lda _sink
        ora _sink+1
        ora _output
        ora _output+1
        ora _paging
        ora _serial
        bne park
keep:   stz $9f03
        lda #1
        rts
park:   php
        sei
        jsr $8500
        plp
        lda #0
        rts
.endproc

.segment "CODE"
; The shell occupies $8000..$BFFF. Banks 1 and 2 hold its two halves
; above their process windows. The editor cannot touch $8000..$85FF.
; The saved extent for an interrupted command is always the full 32 blocks.
.export _shellCopy
.import incsp1, pusha
.proc _shellCopy
        asl
        ora #$80
        sta limit
        ldx #$80
        cmp #$a2
        bne loop
        ldx #$86
loop:   phx
        lda (sp)
        jsr pusha
        plx
        phx
        lda _bankmap+1
        cpx #$a0
        bcc :+
        lda _bankmap+2
:       jsr pusha
        pla
        pha
        ora #$a0
        jsr pusha
        plx
        phx
        lda #0
        jsr _auxblock
        plx
        inx
        inx
        cpx limit
        bcc loop
        jmp incsp1
.segment "BSS"
limit:  .res 1
.endproc
.segment "CODE"
