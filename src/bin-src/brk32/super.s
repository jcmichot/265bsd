; BRK32 is an MP1 process. The kernel saves the supervisor, ZP and stack.
; RAMWorks keeps the arena resident. On base machines AUX0 is time-shared.
.setcpu "65C02"
.org $8000
        jmp start
        .byte "MP1"
        .word 0
        .byte "BR32"
selector: .byte 0
child:  .byte 0
op:     .byte 0
result: .byte 0
index:  .byte 0
vectorIRQ: .word 0
page: .byte 0
.ifdef PCC32
chunks: .byte 0 ; ld32 patches the count at $8014
.assert chunks = $8014, error, "unexpected supervisor layout"
chunkMap: .byte "MAP1"             ; ld32 patches all 16 high bytes
          .res 12,0
.if OVERLAYS
PCC_OVERLAY = 1
overlayCount: .byte 0          ; -V arguments in link command order
.assert overlayCount = $8025, error, "unexpected overlay count offset"
.endif
.endif
start:  sei
.ifdef PCC32
        ; Validate the entire sparse destination list before taking a
        ; lease. The dense fallback accepts a zero in an unused map.
        lda chunks
        beq invalidMap
        cmp #17
        bcs invalidMap
        ldx #0
        lda #0
        sta page
checkMap:
        lda chunkMap,x
        bne :+
        txa
        inc
        asl
        asl
        asl
        sta chunkMap,x
:       cmp #$81
        bcs invalidMap
        cmp page
        bcc invalidMap
        beq invalidMap
        sta page
        and #7
        bne invalidMap
        inx
        cpx chunks
        bne checkMap
        lda chunkMap
        cmp #8
        beq validMap
invalidMap:
        jmp fail
validMap:
.endif
        lda #34          ; distinguish the BRK32 lease from GNU AUX
        sta $9f05
        lda #10
        sta $9f04
        brk
        .byte 91
        cmp #0
        beq acquired
        ldx #msgEnd-msg-1
:       lda msg,x
        sta $9f80,x
        dex
        bpl :-
        lda #1
        sta $9f04
        lda #msgEnd-msg
        sta $9f05
        brk
        .byte 4
fail:   lda #126
        sta $9f04
        brk
        .byte 60
msg:    .byte "BRK32: requires a free AUX or swap slot",10
msgEnd:
acquired:
        lda $9f80
        sta selector
        lda $fffe
        sta vectorIRQ
        lda $ffff
        sta vectorIRQ+1
        lda selector
        bne physical
        lda $9f81
        cmp #2                  ; system plus two 92-block guest extents
        bcs fail
        sta slot
        lda $9f82
        sta base
        lda $9f83
        sta base+1
        ; Keep AUX0 owned by the kernel for the complete BRK 81 run.
        ; Earlier pages go into this guest's exclusive disk extent. The
        ; last one remains in MAIN $9000 and needs no staging I/O.
        stz index
prefetch:
        jsr readChunk
        bcs fail
        lda index
        inc
        jsr compareCount
        beq prefetched
        lda #2
        jsr stage
        bcs fail
        inc index
        bra prefetch
prefetched:
        jsr parkSystem
physical:
        ; Clear the full arena including BSS. Install only file-backed chunks.
        jsr selectWrite
        lda #0
        ldy #0
        ; An absent overlay window belongs to the scheduler, not to
        ; the guest. The first 2 KiB always contain the guest startup.
.if OVERLAYS
lastPage = $c0
.else
lastPage = $a0
.endif
.ifdef PCC32
firstClear = $10
.else
firstClear = 8+CHUNKS*8
.endif
clear:
.repeat lastPage-firstClear,i
        ; The bridge and argument pages are overwritten below.
.if (firstClear+i < $88) .or ((firstClear+i >= $90) .and (firstClear+i < $9b)) .or (firstClear+i >= $9e)
        sta firstClear*$100+i*$100,y
.endif
.endrepeat
        iny
        beq :+
        jmp clear
:
        ldx #0
:       .repeat 8,i
        lda $8800+i*256,x
        sta $8800+i*256,x
        .endrepeat
        .repeat 3,i
        lda $9b00+i*256,x
        sta $9b00+i*256,x
        .endrepeat
        inx
        bne :-
        jsr deselect
        lda #8
        sta page
        lda selector
        bne ramChunks
        ; Consume the last chunk first, before stage reuses MAIN.
        lda index
        asl
        asl
        asl
        clc
        adc #8
        sta page
        jsr copyChunk
        dec index
        lda #8
        sta page
        lda index
        beq ready
        stz index
diskChunks:
        lda #1
        jsr stage
        bcc :+
        jmp diskFailure
:       jsr copyChunk
        lda index
        inc
        jsr compareCount
        bne diskChunks
        bra ready
ramChunks:
        stz index
:       jsr chunk
        bcc loadOK
        jmp fail
loadOK:
        lda index
        jsr compareCount
        bne :-
ready:  jsr arm
        jmp enter
compareCount:
.ifdef PCC32
        cmp chunks
.else
        cmp #CHUNKS
.endif
        rts

selectWrite:
        lda selector
        sta $c073
        stz $c005
        rts
deselect:
        stz $c004
        stz $c073
        rts
; Read a checked MP1 page and copy it while executing from MAIN.
readChunk:
        lda index
        sta $9f04
        stz $9f05
        brk
        .byte 81
        cmp #1
        rts
chunk:  jsr readChunk
        bcs failedPage
copyChunk:
.ifdef PCC32
        ldx index
.ifdef PCC_OVERLAY
        ; Only the resident prefix is sparse. Each overlay has four
        ; contiguous chunks and the same AUX destination addresses.
        cpx chunks
        bcc :+
        lda page
        bra mapped
:
.endif
        lda chunkMap,x
mapped:
.else
        lda page
.endif
        ; Patch only the high destination bytes while writes still
        ; target MAIN. Unrolling eight absolute loads avoids indirect
        ; addressing and reduces each chunk to one 256-step loop.
.repeat 8,i
        sta copyLoop+5+i*6
        inc
.endrepeat
        sta page
        jsr selectWrite
        ldy #0
copyLoop:
.repeat 8,i
        lda $9000+i*$100,y
        sta $0800,y
.endrepeat
        iny
        bne copyLoop
        jsr deselect
        inc index
        clc
failedPage:
        rts
arm:    lda #<trap
        sta $fffe
        lda #>trap
        sta $ffff
        lda selector
        sta $c073
        rts
disarm: stz $c073
        lda vectorIRQ
        sta $fffe
        lda vectorIRQ+1
        sta $ffff
        rts
; The supervisor is copied by kernel fork. Copy the guest before publishing
; the child, excluding the unused lower pages and the unallocated overlay.
duplicate:
.ifdef PCC32
        ; PCC fork has no cc65 high-water byte. Copy all live arena pages.
        stz cutoff
.else
        lda $9f05
        sta cutoff
.endif
        lda #35
        sta $9f05
        lda #10
        sta $9f04
        brk
        .byte 91
        cmp #0
        beq reserved
        jmp bad
reserved:
        lda $9f80
        sta child
        bne copyRAM
        ; A sole foreground parent passes its AUX image to the immediate
        ; child. The normal resume hook already clears cloning otherwise.
        inc cloning
        brk
        .byte 2
        ldx cloning
        beq :+
        stz cloning
        cmp #0
        bne :+
        inc slot
:       rts
copyRAM:
        stz $72
        lda #8
        sta $73
copyNext:
        lda $73
        cmp cutoff
        bne :+
        cmp #8
        bcc :+
        cmp #$88
        bcs :+
        lda #$88
        sta $73
:
        ; Skip the unused bottom of the cc65 stack and supervisor
        ; scratch. The bridge at $8800 and the live stack are private.
        lda $73
        cmp #$90
        bne :+
        lda $21
        cmp #$90
        bcc :+
        cmp #$98
        bcs :+
        sta $73
:       lda $73
        cmp #$98
        bne :+
        lda #$9b
        sta $73
:
        jsr clonePage
        inc $73
        lda $73
.if OVERLAYS
        cmp #$c0
.else
        cmp #$a0
.endif
        beq :+
        jmp copyNext
:
        stz $c073
        brk
        .byte 2
        cmp #0
        bne done
        ldx child
        stx selector
done:   rts
bad:    lda #255
        rts

; The sparse PCC overlay supervisor also needs the enlarged clear
; loop. Put its loader after the scheduler hooks to leave the fixed
; $8500 vectors and all other supervisors unchanged.
.macro emitOverlay
overlay:
        lda $9f04
.ifdef PCC_OVERLAY
        cmp overlayCount
.else
        cmp #OVERLAYS
.endif
        bcs overlayBad
        asl
        asl
        clc
.ifdef PCC_OVERLAY
        adc chunks
.else
        adc #CHUNKS
.endif
        sta index
        lda #$a0
        sta page
.if OVERLAYS
        lda selector
        bne :+
        jmp diskOverlay
:
.endif
:       jsr chunk
        bcs overlayBad
        lda page
        cmp #$c0
        bne :-
        lda #0
        rts
.ifdef PCC_OVERLAY
overlayBad:
        lda #255
        rts
.endif
.endmacro
.ifndef PCC_OVERLAY
overlayBad = bad
emitOverlay
.endif

; AUX0 is shared with the kernel on a base Enhanced IIe. Only
; scheduler entries visit these hooks. A quick IRQ returns in place.
.res $8500-*,0
        jmp parkGuest
        jmp resumeGuest
        jmp mayExchange
        jmp leavePeer
        jmp enterPeer
        jmp inheritGuest
base:   .word 0
slot:   .byte 0
cloning:.byte 0
cutoff: .byte 0
block:  .word 0
action: .byte 0
address:.byte 0
parkGuest:
        stz $68fb
        ; exit(2) discards this guest. Only the system needs restoring.
        lda $9f02
        cmp #60
        beq restoreSystem
        lda slot
        inc
        jsr save
        lda cloning
        beq restoreSystem
        lda #2
        jsr save
restoreSystem:
        lda #0
        jmp load
resumeGuest:
        lda cloning
        beq :+
        stz cloning
        lda $9f03
        bne :+
        inc slot
:       jsr parkSystem
        lda slot
        inc
        jmp load
parkSystem:
        lda #0
        jsr save
        ; Hook revision and extent size. Legacy kernels use a boolean.
        lda #2 + (OVERLAYS <> 0)
        sta $68fb
        rts
save:   ldx #2
        bra transfer
load:   ldx #1
transfer:
        sta guest
        stx action
        jsr extent
        jsr saveZP
        lda #8
        sta address
        bra nextBlock
extent: tax
        lda base
        sta block
        lda base+1
        sta block+1
        cpx #0
        beq prepare
addSlot: clc
        lda block
        adc #92
        sta block
        bcc :+
        inc block+1
:       dex
        bne addSlot
prepare:
        rts
saveZP:
        ; Preserve the process and compiler zero pages across firmware.
        ldx #$99
:       lda $00,x
        sta $9800,x
        dex
        cpx #$1f
        bne :-
        rts
; Temporary use of the beginning of the assigned guest extent. Every
; staged chunk is consumed before the first scheduler snapshot.
stage:  sta action
        lda slot
        inc
        jsr extent
        lda index
        asl
        asl
stageOffset:
        clc
        adc block
        sta block
        bcc :+
        inc block+1
:       jsr saveZP
        lda #$90
        sta address
stageBlock:
        lda address
        jsr firmware
        bcs stageDone
        jsr advanceBlock
        lda address
        cmp #$98
        bne stageBlock
        clc
stageDone:
        php
        jsr restoreZP
        plp
        rts
nextBlock:
        jsr skipBlock
        bcs advance
        lda action
        cmp #2
        bne issue
        ldx #3
        jsr move
issue:  lda #$76
        jsr firmware
        bcs diskFailure
        lda action
        cmp #1
        bne advance
        ldx #5
        jsr move
advance:
        jsr advanceBlock
        lda address
        cmp #lastPage
        bne nextBlock
restoreZP:
        ldx #$99
:       lda $9800,x
        sta $00,x
        dex
        cpx #$1f
        bne :-
        rts
firmware:
        sta $45
        lda action
        sta $42
        lda $0883
        sta $43
        stz $44
        lda block
        sta $46
        lda block+1
        sta $47
        jmp $0880
advanceBlock:
        inc block
        bne :+
        inc block+1
:       inc address
        inc address
        rts
move:   stz $70
        stz $72
        lda address
        ldy #$76
        cpx #3
        beq :+
        tay
        lda #$76
:       sta $71
        sty $73
        jmp $d040
diskFailure:
        ; Never resume a process with a partially restored AUX map.
        stz $68fb
        sei
        lda $03f3
        sta $03f4
        bit $c082               ; reset through ROM, not Language Card RAM
        jmp ($fffc)

.if OVERLAYS
; Keep AUX0 in system mode for all four BRK 81 requests. Replace only
; the guest snapshot's last sixteen blocks, at (page-$08)/2. The old
; overlay remains available until the first page read succeeds.
diskOverlay:
        jsr parkGuest
nextOverlay:
        jsr readChunk
        bcs overlayError
        lda #2
        sta action
        lda slot
        inc
        jsr extent
        lda page
        sec
        sbc #8
        lsr
        jsr stageOffset
        bcs diskFailure
        inc index
        lda page
        clc
        adc #8
        sta page
        cmp #$c0
        bne nextOverlay
        jsr resumeGuest
        lda #0
        rts
overlayError:
        jsr resumeGuest
        lda #255
        rts
.endif

; Both sides of the RAMRD transition contain these exact instructions.
.include "sparse.inc"

.ifdef PCC_OVERLAY
emitOverlay
.endif

.res $8800-*,0
enter:  stz $c005
        stz $c003
        cli
        jmp $0800
readPage:
        stz $c003
        ldy #0
:       lda ($72),y
        sta $9000,y
        iny
.repeat 7
        lda ($72),y
        sta $9000,y
        iny
.endrepeat
        bne :-
        stz $c002
        rts
.macro mailbox
        lda $9f04
        sta $9f04
        lda $9f05
        sta $9f05
        ldx #47
:       lda $9f10,x
        sta $9f10,x
        dex
        bpl :-
        ldx #127
:       lda $9f80,x
        sta $9f80,x
        dex
        bpl :-
.endmacro
trap:   pha
        phx
        phy
        stz $c004
        tsx
        lda $0104,x
        and #16
        beq irq
        sec
        lda $0105,x
        sbc #1
        sta $70
        lda $0106,x
        sbc #0
        sta $71
        lda ($70)
        sta op
        ; A yield has no arguments and returns no mailbox data.
        cmp #0
        beq copied
        mailbox
        lda ($70)
        cmp #75
        bne copied
        jmp marshal
irq:    stz $c002
        jsr disarm
        ; Chain the real IRQ through the kernel. RTI returns here with I set,
        ; even when the interrupted task slept across a scheduler turn.
        lda #>irqReturn
        pha
        lda #<irqReturn
        pha
        php
        tsx
        lda $0101,x
        and #$ef
        sta $0101,x
        jmp (vectorIRQ)
irqReturn:
        jsr arm
        stz $c005
        bra restore
copied: stz $c002
        jsr disarm
        lda op
        cmp #2
        beq clone
        cmp #81
        beq map
        cmp #91
        beq reject
        cmp #255
        beq reject
        sta syscall
        brk
syscall:.byte 0
        bra resume
reject: lda #255
        bra resume
clone:  jsr duplicate
        bra resume
map:    jsr overlay
resume: sei
        sta result
        jsr arm
        stz $c005
        lda op
        beq restore
        mailbox
        tsx
        lda result
        sta $0103,x
restore:
        stz $c003
        ply
        plx
        pla
        rti
.include "../../bash/gnu/exec.s"
.include "pair.inc"
.include "scan.inc"
.res $9000-*,0
