; Fast path for a foreground pair on a base machine. The kernel supplies
; the slot in A and the address of tasks[0] in X/Y. Keep $74 unchanged.
mayExchange:
        cmp #2
        bcs refuse
        cmp slot
        bne refuse
        stx $70
        sty $71
        lda $9f02
        ora cloning
        ora $7080               ; taskAlarm[0..1]
        ora $7081
        ora $7082
        ora $7083
        ora $0200               ; wakeAt[0..1]
        ora $0201
        ora $0202
        ora $0203
        bne refuse
        lda $c000
        cmp #$83
        beq refuse
        cmp #$9a
        beq refuse
        lda ($70)
        cmp #1
        bne refuse
        ldy #39                 ; sizeof(Process), checked in process.c
        lda ($70),y
        cmp #1
        bne refuse
.repeat 6,i
        ; retry, pending signal, or another task requires a full pass.
        .if i < 2
        ldy #3+39*i
        .elseif i < 4
        ldy #12+39*(i-2)
        .else
        ldy #39*(i-2)
        .endif
        lda ($70),y
        bne refuse
.endrepeat
        clc
        rts
refuse: sec
        rts

; Preserve the outgoing map outside the MAIN supervisor for one
; handoff only. The system tail is needed only for a slot-1 transfer.
; A pure yield saves exactly eight supervisor blocks and the mailbox.
leavePeer:
        lda slot
        inc
        jsr save
        ldx #$86
:       lda hole,x
        sta $9900,x
        dex
        dex
        bne :-
.if OVERLAYS
        lda slot
        bne :+                  ; slot 1 will overwrite its own context
        ldx #1
        bra systemTail
:
.endif
        rts
enterPeer:
.if OVERLAYS
        lda slot
        bne :+                  ; slot 1 only read its own context
        ldx #2
        jsr systemTail
:
.endif
        inc handoff
        lda slot
        inc
        jsr load
        stz handoff
        rts
.if OVERLAYS
systemTail:
        stz guest
        stx action
        lda #0
        jsr extent
        lda #76
        clc
        adc block
        sta block
        bcc :+
        inc block+1
:       jsr saveZP
        lda #$a0
        sta address
tailBlock:
        lda action
        cmp #2
        bne :+
        ldx #3
        jsr move
:       lda #$76
        jsr firmware
        bcc :+
        jmp diskFailure
:       lda action
        cmp #1
        bne :+
        ldx #5
        jsr move
:       jsr advanceBlock
        lda address
        cmp #$b0
        bne tailBlock
        ; Skip seven unused blocks, then transfer index 15 at $BE00.
        lda block
        clc
        adc #7
        sta block
        bcc :+
        inc block+1
:       lda #$be
        sta address
        jmp nextBlock
.endif

; Policy checks have already established an empty task slot 1 and
; scheduler inheritance. The parent has a disk snapshot, the child
; inherits live AUX0 and enters before any kernel AUX user can run.
inheritGuest:
        lda slot
        bne fullFork
        lda cloning
        beq fullFork
        lda #1
        jmp save
fullFork:
        jmp parkGuest
