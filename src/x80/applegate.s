; Foreground Apple IIe takeover. Both copies of this code must have
; identical addresses across RAMRD transitions. State lives in MAIN.
.setcpu "65C02"
.export _enterBasic, _programEnd, _interrupted, _hasJobs, _hasTimer
.import _basicSlice
.segment "GATE"
_programEnd: .word 0
_interrupted: .byte 0
_hasJobs: .byte 0
_hasTimer: .byte 0
hostSP: .byte 0
guestSP: .byte 0
budget: .byte 0

; Exchange kernel/application and guest, excluding the common gate.
; Host zero page and stack never move. ALTZP selects the guest pair.
exchange:
        stz $70
        lda #2
        sta $71
        ldy #0
loop:   lda ($70),y
        tax
        sta $c003
        lda ($70),y
        sta $c002
        sta ($70),y
        txa
        sta $c005
        sta ($70),y
        sta $c004
        iny
        bne loop
        inc $71
        lda $71
        cmp #$b0
        bne loop
        rts
mirror:
        sta $c005
        ldx #$b0
        lda #$b9
        jsr transfer
        sta $c004
        rts

.macro jumpat address,dest
        lda #$4c
        sta address
        lda #<dest
        sta address+1
        lda #>dest
        sta address+2
.endmacro
.macro disable token
        lda #<(denied-1)
        sta $d000+2*(token-$80)
        lda #>(denied-1)
        sta $d001+2*(token-$80)
.endmacro
_enterBasic:
        php
        sei
        cld
        tsx
        stx hostSP
        jsr mirror
        jsr exchange
        jsr videoSwap
        ; Install the stream hooks above BASIC before the bridge borrows BC00.
        ldx #0
:       lda $bc00,x
        sta $ac00,x
        lda $bd00,x
        sta $ad00,x
        stz $ae00,x
        stz $af00,x
        inx
        bne :-
        sta $c009
        ldx #$ff
        txs
        lda #0
:       sta $00,x
        dex
        bne :-
        ; Read motherboard ROM, write AUX bank 1 of the Language Card.
        bit $c089
        bit $c089
        stz $70
        lda #$d0
        sta $71
        ldy #0
:       lda ($70),y
        sta ($70),y
        iny
        bne :-
        inc $71
        bne :-
        bit $c08b
        bit $c08b
        lda $d7d5
        cmp #$20
        bne incompatible
        lda $d7d6
        cmp #$58
        bne incompatible
        lda $d7d7
        cmp #$d8
        bne incompatible
        lda $d441
        cmp #$20
        bne incompatible
        lda $d442
        cmp #$2e
        bne incompatible
        lda $d443
        cmp #$d5
        bne incompatible
        lda $f1db
        cmp #$6c
        bne incompatible
        lda $e76d
        cmp #$a0
        bne incompatible
        lda $e77b
        cmp #$20
        bne incompatible
        lda $e797
        cmp #$b1
        bne incompatible
        lda $f19a
        cmp #$f0
        bne incompatible
        lda $f1bf
        cmp #$20
        beq patch
incompatible:
        lda #3
        sta _interrupted
        jmp finish
patch:
        ; Bound the original cold-start RAM probe and replace NEW with RUN.
        lda #$ac
        sta $f17a
        lda #$fc
        sta $f19a
        jumpat $f181,$f195
        jumpat $f1bf,run
        lda _programEnd+1
        sta fileMode
        ; The ROM prompt begins with JSR $DAFB. Restore console I/O here.
        jumpat $d43c,prompt
        jumpat $e797,waitLoop
        lda #$20
        sta $e76d
        lda #<peek
        sta $e76e
        lda #>peek
        sta $e76f
        lda #$ea
        sta $e770
        jumpat $d858,poll
        jumpat $e77b,poke
        ; Keep the ROM expression parser for both PR# and IN#.
        jumpat $f1e5,selectOutput
        jumpat $f1de,selectInput
        jumpat $f1db,safeCall
        lda #<direct
        sta $d442
        lda #>direct
        sta $d443
        disable $9a
        disable $a3
        disable $a4
        disable $a7
        disable $a8
        disable $af
        disable $b6
        disable $b7
        lda #<irq
        sta $fffe
        lda #>irq
        sta $ffff
        lda #40
        sta $21
        lda #24
        sta $23
        lda #$ff
        sta $32
        lda #<dosOut
        sta $36
        lda #>dosOut
        sta $37
        sta $39
        lda #<key
        sta $38
        lda #>key
        sta $39
        jsr $fc58
        jmp $f128
run:
.ifdef HIGH_BASIC
        ; Keep the world and first HGR page below the program.
        lda #$40
        sta $68
.else
        ; The ROM prompt is left intact in direct mode.
        lda _programEnd+1
        bne loaded
        jsr $d64b
        jsr showHelp
        lda _hasTimer
        beq :+
        cli
:       jmp $f1c2
.endif
loaded:
        lda _programEnd
        sta $69
        sta $af
        lda _programEnd+1
        sta $6a
        sta $b0
        jsr $d665
        lda _hasTimer
        beq :+
        cli
:       jmp $d7d2
; Key input and WAIT have their own loops below the statement dispatcher.
; Both must offer the same escape and scheduler opportunities as NEWSTT.
key:
        bit direction
        bmi streamKey
keyboard:
        jsr poll
        lda $c000
        bpl keyboard
.ifdef HIGH_BASIC
        ; A key can arrive between poll and the second keyboard read.
        ; Leave the strobe set so poll handles Ctrl-C on the next pass.
        cmp #$83
        beq keyboard
.endif
        bit $c010
        rts
streamKey: jmp readChar
waitLoop:
        jsr poll
        jsr peek
        eor $86
        and $85
        beq waitLoop
        rts
peek:
        lda $51
        cmp #$c0
        bcc allowed
        bne denied
        lda $50
        beq allowed
        cmp #$10
        beq allowed
        cmp #$30
        beq allowed
        cmp #$50
        bcc denied
        cmp #$58
        bcc allowed
        cmp #$61
        bcc denied
        cmp #$68
        bcs denied
allowed:
        ldy #0
        lda ($50),y
        rts
poke:
        jsr $e746
.ifdef HIGH_BASIC
        ; Only the mixed text window and ONERR reset used by this edition.
        lda $51
        bne :+
        lda $50
        cmp #34
        bne checkError
        cpx #20
        beq store
checkError:
        cmp #216
        bne denied
        cpx #0
        beq store
:
.endif
        lda $51
        cmp #4
        bcc denied
        cmp #$ac
        bcc store
        cmp #$c0
        bne denied
        ; Only the strobe, speaker and simple display switches.
        lda $50
        cmp #$10
        beq store
        cmp #$30
        beq store
        cmp #$50
        bcc denied
        cmp #$58
        bcs denied
store:  txa
        sta ($50)
        rts
denied:
        lda #4
        sta _interrupted
        jmp finish

; Dispatch the installed 265BSD IRQ vector in AUX, on the host stack.
; The synthetic interrupt frame returns to the mirrored gate via RTI.
irq:
        pha
        phx
        phy
        ; Enhanced monitor temporarily hides the slot ROMs, including VIA.
        lda $c018
        pha
        sta $c000
        lda $c015
        pha
        sta $c006
        tsx
        stx guestSP
        sta $c008
        ldx hostSP
        txs
        sta $c003
        sta $c005
        lda #>resume
        pha
        lda #<resume
        pha
        php
        jmp ($fffe)
resume:
        sta $c002
        sta $c004
        sta $c009
        ldx guestSP
        txs
        pla
        bpl :+
        sta $c007
:       pla
        bpl :+
        sta $c001
:       ply
        plx
        pla
        rti

; ISCNTC is reached on every statement, including GOTO to itself.
poll:
        lda $c000
        cmp #$83
        bne :+
        bit $c010
        jsr stopStream
        lda #1
        sta _interrupted
        jmp finish
:       dec budget
        bne done
        lda _hasJobs
        beq done
        jsr callback
done:   lda $c000
        cmp #$83
        rts
callback:
        php
        sei
        pha
        lda $c018
        sta storeState
        sta $c000
        phx
        phy
        tsx
        stx guestSP
        sta $c008
        ldx hostSP
        txs
        lda parked
        beq routeRequest
        lda #2
        sta restart
        lda count
        bne wakeNear
        lda _action
        cmp #5
        bne wakeNear
        lda _request
        beq wakeNear
        stz restart
wakeNear: jmp textWake
routeRequest:
        lda count
        bne fullSlice
        lda _request
        beq fullSlice
        jsr fileService
        lda restart
        beq fileDone
        stz restart
        cmp #1
        beq finish
        bra routeRequest
fullSlice:
        sta $c00c
        jsr videoSwap
doExchange:
        jsr exchange
        jsr _basicSlice
        ; _run may have re-enabled IRQs. Do not expose a half-swapped
        ; timer vector or a zero source selector during the exchange.
        sei
        jsr mirror
        jsr exchange
        jsr videoSwap
fileDone:
        sta $c009
        bit storeState
        bpl :+
        sta $c001
:       lda _wide
        beq :+
        sta $c00d
:       ldx guestSP
        txs
        ply
        plx
        pla
        plp
        lda _interrupted
        bne finish
        rts
finish:
        sta $c006
        sei
        cld
        sta $c000
        sta $c054
        sta $c051
        sta $c00c
        sta $c008
        ldx hostSP
        txs
        lda parked
        beq :+
        lda #1
        sta restart
        jmp textWake
:       jsr videoSwap
        jsr exchange
        plp
        rts

; Only dispatch exact monitor entry addresses. The original CALL parser
; evaluates the signed address into $50/$51 before reaching this jump.
safeCall:
        ldx #callsEnd-calls-2
:       lda calls,x
        cmp $50
        bne next
        lda calls+1,x
        cmp $51
        beq permit
next:   dex
        dex
        bpl :-
        jmp denied
permit: jmp ($50)
calls:  .word $fc58,$fc9c,$fd8e,$ff3a,$fb39,$fb40
callsEnd:

; Interpose only on the direct prompt. Numbered lines and plain RUN go
; straight to the original tokenizer without a bank exchange.
direct:
        jsr editLine
        ; EXIT is a direct command, not a token in stored programs.
        ldx #0
:       lda $200,x
        and #$df
        cmp exitWord,x
        bne checkFiles
        inx
        cpx #4
        bne :-
:       lda $200,x
        beq exitNow
        cmp #$20
        bne checkFiles
        inx
        bra :-
exitNow:
        inc _normalExit
        jmp finish
exitWord: .byte "EXIT"
checkFiles:
        ldx #0
match:  ldy #0
letter: lda keywords,x
        beq boundary
        lda $0200,y
        and #$df
        cmp keywords,x
        bne skip
        iny
        inx
        bra letter
boundary:
        lda $0200,y
        cmp #' '
        beq candidate
        cmp #0
        bne skip
        ; Plain RUN is the last keyword and stays in the ROM.
        lda keywords+1,x
        beq original
        bra candidate
skip:   lda keywords,x
        inx
        cmp #0
        bne skip
        lda keywords,x
        bne match
original:
        ldx #$ff
        ldy #1
        lda #0
        rts
keywords:
        .byte "BLOAD",0,"BSAVE",0,"CAT",0,"CATALOG",0,"PREFIX",0,"LOAD",0,"SAVE",0,"RUN",0,0
candidate:
        ldx #0
:       lda $200,x
        sta _request,x
        beq copied
        cpx #126
        bcs tooLong
        inx
        bra :-
tooLong:
        stz _request
        jmp denied
copied: stz _action
        jsr dispatch
        lda _action
        beq original
        pla
        pla
        jmp $d43c
dispatch:
        ; Capture guest TXTTAB and VARTAB before switching zero pages.
        ldx #3
:       lda $67,x
        sta _basicBounds,x
        dex
        bpl :-
        ; Preserve the interpreter's scratch pointer across catalog pages.
        lda $50
        pha
        lda $51
        pha
service:
        jsr callback
        lda _action
        cmp #2
        beq install
        cmp #3
        beq install
        stz $50
        lda #$ba
        sta $51
print:
        lda ($50)
        beq printed
        ora #$80
        jsr $fdf0
        inc $50
        bne print
        inc $51
        bra print
printed:
        lda _action
        cmp #4
        beq service
        stz _request
        pla
        sta $51
        pla
        sta $50
        rts
install:
        ; A replaced program cannot return into the old PRINT or GOSUB.
        ; Discard its frames before ROM CLR rebuilds the BASIC stack.
        ldx #$ff
        txs
        stz _request
        lda _action
        cmp #3
        bne loadOnly
        jmp loaded
loadOnly:
        lda _programEnd
        sta $69
        sta $af
        lda _programEnd+1
        sta $6a
        sta $b0
        jsr $d665
        jmp $d43c

.export _action,_request
_action: .byte 0
_request: .res 128,0
.segment "STREAM"
; CSW receives high-bit characters. Defer VFS operations until CR.
; Keep a partial command invisible to the scheduler between PRINTs.
count: .byte 0
dosOut:
        php
        pha
        phx
        phy
        ldx count
        bne collect
        cmp #$84
        beq startDos
        ldx direction
        bmi consumed              ; suppress INPUT prompt and echo
        bne writeChar
console:
        ply
        plx
        pla
        plp
        jmp $fdf0
startDos:
        jsr stopStream
        stz streamError
        inc count
        bra consumed
collect:
        cmp #$8d
        beq execute
        cpx #128
        bcc :+
        jmp denied
:
        and #127
        bne :+
        jmp denied
:
        sta _request-1,x
        stz streamError
        inc count
        bra consumed
execute:
        stz count
        stz _request-1,x
        jsr closeAll
        bcs consumed
        lda _request
        beq consumed
        lda #5              ; distinguish CSW from the direct prompt
        sta _action
        jsr dispatch
        ldx streamError
        beq consumed
        bit $d8
        bpl consumed
        jmp $d412
consumed:
        ply
        plx
        pla
        plp
        rts

; AE00..AFFF is shared with apltext.h through guestPage. The stream
; remains in MAIN while AUX0 executes the VFS callback.
direction = $ae00           ; 0 console, 1 write, $80 read
used      = $ae01
available = $ae02
lastCR    = $ae05
streamError = $ae06
bytes     = $afb0           ; last 80 bytes of the shared sector
fileMode: .byte 0
prompt:
        jsr stopStream
        stz count
        lda fileMode
        beq :+
        jmp finish
:       jsr $dafb
        jmp $d43f

writeChar:
        and #$7f
        cmp #13
        bne :+
        lda #10
:       ldx used
        sta bytes,x
        inc used
        lda used
        cmp #80
        bne consumed
        jsr flushText
        bra consumed

stopStream:
        lda direction
        beq stopped
        bmi stopRead
        jsr flushText
        stz direction
stopped:
        rts
stopRead:
        ; Leave the read index intact for the next text operation.
        stz direction
        rts

flushText:
        lda used
        beq stopped
        lda #1
        bra serviceText
readChar:
        phx
        phy
nextByte:
        lda used
        cmp available
        bcc haveByte
        lda #2
        jsr serviceText
haveByte:
        ldx used
        inc used
        ; Normalize Unix, Apple and CRLF records, even across a refill.
        lda bytes,x
        and #$7f
        ldx lastCR
        stz lastCR
        cmp #10
        bne :+
        cpx #0
        bne nextByte
        lda #13
        bra returnByte
:       cmp #13
        bne returnByte
        inc lastCR
returnByte:
        ora #$80
        ply
        plx
        rts

; Internal operations bypass the PRINT parser but use its bank switch.
; An I/O error cannot resume a partially completed INPUT or PRINT.
serviceText:
        sta _request
        stz _request+1
        lda #5
        sta _action
        jsr dispatch
        lda $ba00
        beq stopped
        stz direction
        stz used
        bit $d8
        bpl :+
        ldx streamError
        bne report
        ldx #8
report: jmp $d412
:       jsr $d683
        jmp $d43c
.segment "GATE"
.export _wide,_normalExit
_wide:       .byte 0
_normalExit: .byte 0
storeState:  .byte 0
; IN#3 still uses the local keyboard. Keep the 265BSD poll hook and
; display a block at the firmware's 80-column cursor while waiting.
; The firmware window pointer ($28) is a MAIN address. With 80STORE
; active, PAGE2 selects even characters. Always restore PAGE1 before
; yielding to the kernel, and never write outside text page one.
key80:
        bit direction
        bmi basicKey
        lda _wide
        beq basicKey
        bit $c018
        bpl basicKey
        lda $29
        cmp #4
        bcc basicKey
        cmp #8
        bcs basicKey
        lda $057b
        cmp #80
        bcs basicKey
        phy
        jsr cursorBank
        lda ($28),y
        pha
        lda #$20
        sta ($28),y
        sta $c054
        jsr key
        sta lastKey
        jsr cursorBank
        pla
        sta ($28),y
        sta $c054
        ply
        lda lastKey
        rts
basicKey:
        jmp key
cursorBank:
        lda $057b
        lsr
        tay
        bcs :+
        sta $c055
:       rts
lastKey: .byte 0


; While BASIC owns the display, AUX $0400 is the even half of each
; row. Exchange it with the saved host text in AUX $BC00. The gate
; is mirrored only through $B7FF, and IRQs are masked by the caller.
videoSwap:
        sta $c003
        sta $c005
        ; Swap four pages using the zero-page scratch shared with exchange.
        stz $70
        stz $72
        lda #4
        sta $71
        lda #$bc
        sta $73
        ldy #0
:       lda ($70),y
        tax
        lda ($72),y
        sta ($70),y
        txa
        sta ($72),y
        iny
        bne :-
        inc $73
        inc $71
        lda $71
        cmp #8
        bne :-
        sta $c004
        sta $c002
        rts

selectInput:
        jsr $e6f8
        cpx #0
        beq plainKey
        cpx #3
        bne rejectSlot
wideKey:
        lda #<key80
        ldx #>key80
        bra vector
plainKey:
        lda #<key
        ldx #>key
vector: sta $38
        stx $39
        rts
rejectSlot:
        jmp denied
selectOutput:
        jsr $e6f8
        cpx #0
        beq narrow
        cpx #3
        bne rejectSlot
        lda #80
        sta $21
        stx _wide
        ; PR#3 must provide a cursor even before the first IN#3.
        jsr wideKey
        sta $c001
        sta $c00d
        bra homeText
narrow:
        jsr plainKey
        stz _wide
        sta $c00c
        sta $c000
        lda #40
        sta $21
homeText:
        sta $c051
        sta $c054
        sta $c056
        stz $20
        stz $22
        stz $24
        stz $25
        stz $057b
        lda #24
        sta $23
        jmp $fc58
.ifndef HIGH_BASIC
showHelp:
        ldx #0
:       lda help,x
        beq :+
        phx
        ora #$80
        jsr $fded
        plx
        inx
        bra :-
:       rts
.endif
.export _basicBounds
_basicBounds: .res 4
.segment "STREAM"
help:   .byte "265BSD APPLESOFT",13,"COPY AND TRAP FROM ROM",13
        .byte "CAT CATALOG PREFIX LOAD SAVE RUN",13
        .byte "BLOAD BSAVE EXIT TO SHELL",13
        .byte "CTRL-D OPEN CLOSE READ WRITE APPEND",13
        .byte "CTRL-D DELETE RENAME",13
        .byte "PR#3 80 COL   PR#0 40 COL   IN#3 IN#0",13,0
.assert *-help < 256,error,"help exceeds 8-bit index"
.segment "GATE"
; The ROM calls this gate with main zero page and stack selected.
; Keep both halves of the text page visible. Only the guest request,
; reply and the host's saved text travel between MAIN and AUX0.
.import _fileCommand
.export _guestPage
fileService:
        ; Directory lookup can invoke the RAMWorks tmpfs driver.
        ; Its STX $C073 at $100E must fetch the next opcode from MAIN.
        ; Handle both cases of CAT/CATALOG and paginated replies.
        lda _action
        cmp #4
        beq directory
        lda _request
        and #$df
        cmp #'C'
        bne auxPath
directory:
        jsr videoSwap
        jsr exchange
        jsr _fileCommand
        sei
        jsr mirror
        jsr exchange
        jmp videoSwap
auxPath:
        jsr mirror
        sta $c003
        ldx #$bc
        lda #$c0
        jsr transfer
        sta $c005
        jsr _fileCommand
        sei
        sta $c004
        ldx #$b0
        lda #$b9
        jsr transfer
        ldx #$ba
        lda #$bc
        jsr transfer
        sta $c002
        sta $c005
        ldx #$bc
        lda #$c0
        jsr transfer
        sta $c004
        rts
transfer:
        stx $71
        stz $70
        sta $72
        ldy #0
; Keep the gate below the fixed $B7FA entry.
:       lda ($70),y
        sta ($70),y
        iny
        bne :-
        inc $71
        lda $71
        cmp $72
        bne :-
        rts
; A = first MAIN page, X = 1 read / 2 write. The C caller runs
; entirely in AUX. No switches while copying a pair of pages.
_guestPage:
        sta $71
        stz $70
        stz $72
        lda #$ba
        sta $73
        ldy #0
        dex
        bne toGuest
        sta $c002
        ldx #2
:       lda ($70),y
        sta ($72),y
        iny
        bne :-
        inc $71
        inc $73
        dex
        bne :-
        sta $c003
        rts
toGuest:
        sta $c004
        ldx #2
:       lda ($72),y
        sta ($70),y
        iny
        bne :-
        inc $71
        inc $73
        dex
        bne :-
        sta $c005
        rts
.export _poolBase,_diskCall,_poolBanks,_cacheTags
_poolBase: .word 0
_diskCall: .word 0
_poolBanks: .res 16,0
_cacheTags: .res 4,0
; Entry used by the kernel's moveblock when executing from AUX0.
; $70/$72 identify the source/destination, $74 is the direction.
; AUX0 pool blocks belong to the host snapshot while BASIC is active.
.export _cachePages
_cachePages:
        stx $76
        ldx #1
        and #$ff
        bpl :+
        inx
        and #127
:       stx $74
        sta $77
        lda #$80
        sta $78
        jmp againFrame
; The text overlay calls this vector with an empty reply. Preserve the
; host call chain under the IRQ stack. Only MAIN serves the guest.
textPause:
        sei
        ; Keep the cache metadata created by the first overlay load.
        sta $c004
        ldx #3
:       lda _cacheTags,x
        sta _cacheTags,x
        dex
        bpl :-
        sta $c002  ; RAMWRT already points at MAIN above
        lda hostSP
        sta parked
        tsx
        stx hostSP
        stz $ba00
        lda #1
        sta _action
        jmp fileDone

; Resume the nested host call. A pending exit or scheduler request
; first unwinds the overlay and restores the normal resident image.
textWake:
        lda parked
        sta hostSP
        stz parked
        sta $c005
        ldx #0
:       lda $b000,x
        sta $b000,x
        lda $b500,x
        sta $b500,x
        lda $b600,x
        sta $b600,x
        inx
        bne :-
        lda restart
        sta restart
        sta $c003
        sta $c005
        lda restart
        rts
parked: .byte 0
restart: .byte 0
.res $7fa-(*-_programEnd),0
        jmp textPause
        jmp replayRequest
.res $800-(*-_programEnd),0
poolMove:
        cmp #0
        bne crossBank
        ldx #0
        ldy $74
        dey
        beq :+
        ldx #2
:       lda $71,x
        lsr
        dec
        ldy _poolBanks+2
        beq poolDisk
        ; Fifteen frames per bank, skipping bank 8 (tmpfs metadata).
        ldy #2
:       cmp #15
        bcc :+
        sbc #15
        iny
        bra :-
:       inc
        asl
        sta $71,x
        cpy #8
        bcc :+
        iny
:       lda _poolBanks,y
crossBank:
        ; The LC primitive copies AUX -> MAIN then MAIN -> AUX.
        ; MAIN $BA00 is unused until the command reply is published.
        tax
        ldy #0
        lda $74
        dec
        beq :+
        txa
        tay
        ldx #0
:       sty $75
        lda $72
        pha
        lda $73
        pha
        stz $72
        lda #$ba
        sta $73
        sta $c002
        sta $c004
        stx $c073
        ldx #3
        jsr $d040
        pla
        sta $73
        pla
        sta $72
        stz $70
        lda #$ba
        sta $71
        lda $75
        sta $c073
        jsr writeFrame
        stz $c073
        sta $c005
        sta $c003
        rts
poolDisk:
        ; cc65 fastcall block(op, host + frame, ptr).
        clc
        adc _poolBase
        pha
        lda _poolBase+1
        adc #0
        pha
        sec
        lda $80
        sbc #3
        sta $80
        bcs :+
        dec $81
:       ldy #1
        pla
        sta ($80),y
        pla
        sta ($80)
        iny
        lda $74
        sta ($80),y
        txa
        eor #2
        tay
        ldx $71,y
        lda $70,y
        jmp (_diskCall)
; AX = first snapshot frame (X), count with store flag in bit 7 (A).
; These frames never coexist with a scheduler snapshot.
againFrame:
        stz $70
        stz $72
        lda $78
        cmp #$ac
        bne :+
        lda #$c0
        sta $70
        lda #$aa
:       sta $71
        lda $76
        ldx #9
        sec
        sbc #90
:       cmp #15
        bcc frameReady
        sbc #15
        inx
        bra :-
frameReady:
        inc
        asl
        sta $73
        lda $74
        dec
        bne :+
        ldy $70
        sty $72
        stz $70
        ldy $71
        lda $73
        sta $71
        sty $73
:       lda _poolBanks,x
        jsr crossBank
        inc $78
        inc $78
        inc $76
        dec $77
        bne againFrame
        rts
.assert *-_programEnd <= $900,error,"gate overlaps command reply"

replayRequest:
        lda #2
        sta restart
        rts
.segment "EDITOR"
; Prompt-only editor. Keep the line in $0200 rather than picking up
; screen bytes from the wrong video bank on right arrow. The unused
; suffix can be recalled until a replacement character is typed.
editLine:
        stx $33
        txa
        jsr $fded
        ldx #0
        stz extent
editNext:
        phx
        jsr editKey
        plx
        cmp #$8d
        beq enterLine
        cmp #$88
        beq eraseOne
        cmp #$ff
        beq eraseOne
        cmp #$95
        beq recall
        cmp #$98
        beq clearLine
        cmp #$a0
        bcc editNext
        cpx #239
        bcs editNext
        sta $0200,x
        inx
        stx extent
echoKey:
        phx
        jsr $fded
        plx
        bra editNext
recall:
        cpx extent
        bcs editNext
        lda $0200,x
        inx
        bra echoKey
eraseOne:
        cpx #0
        beq editNext
        jsr rubout
        bra editNext
clearLine:
        cpx #0
        beq editNext
        jsr rubout
        bra clearLine
rubout:
        dex
        phx
        lda #$88
        jsr $fded
        lda #$a0
        jsr $fded
        lda #$88
        jsr $fded
        plx
        rts
enterLine:
        phx
        jsr $fded
        plx
        jmp $d533
extent: .byte 0

; A bare CLOSE following a completed native flush needs no VFS call.
; startDos has already drained output. Channels hold no open kernel fd.
; A suspended host frame is always resumed through the regular path.
closeAll:
        lda parked
        bne regular
        lda _request+5
        bne regular
        ldx #4
:       lda _request,x
        and #$df
        cmp closeWord,x
        bne regular
        dex
        bpl :-
        inx
:       stz $ae00,x
        stz $af00,x
        inx
        bne :-
        stz _request
        sec
        rts
regular:
        clc
        rts
closeWord: .byte "CLOSE"

; The monitor can flash the cell before calling our keyboard vector.
; Own the 40-column cursor here and restore its exact glyph before echo.
editKey:
        lda _wide
        bne monitorKey
        ldy $24
        cpy #40
        bcs monitorKey
        lda ($28),y
        pha
        lda #$20
        sta ($28),y
        jsr key
        tax
        pla
        ldy $24
        sta ($28),y
        txa
        rts
monitorKey:
        jmp $fd0c

; MAIN remains readable while stores target the selected AUX bank.
; Patch the page operands before switching RAMWRT. Unaligned tails
; still need the LC pointer routine.
writeFrame:
        lda $72
        beq alignedFrame
        ldx #5
        jmp $d040
alignedFrame:
        lda $73
        sta frameLoop+5
        sta frameLoop+11
        inc
        sta frameLoop+17
        sta frameLoop+23
        sta $c005
        ldy #127
frameLoop:
.repeat 4,I
        lda $ba00+128*I,y
        sta $0000+128*(I .mod 2),y
.endrepeat
        dey
        bpl frameLoop
        sta $c004
        rts
.assert *-editLine <= $100,error,"editor overlaps MAIN staging"
