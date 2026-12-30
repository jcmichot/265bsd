.setcpu "65C02"
.export _disk, _flush, _banks, _run, _install
.import _second
.import _pos, _emit, _getbyte, _channel
.segment "CODE"
; Le pilote ProDOS lit les paramètres à $42..$47.
_disk:
        php
        sei
        lda $0883
        ora _second
        sta $43
        ; La ROM du contrôleur peut utiliser la page zéro du compilateur.
        ldx #$19
:       lda $80,x
        pha
        dex
        bpl :-
        lda _second
        beq regularDisk
        ; Une unité .po déclarée par Lua a priorité sur le lecteur physique.
        cmp #64
        bcc physical
        cmp #78
        bcs physical
        and #15
        tax
        lda $02c8,x
        cmp #254
        bne physical
        lda _second
        sta $43
        bra regularDisk
physical: jsr selectDisk
        bra checkDisk
regularDisk: jsr $0880
checkDisk:
        bcs :+
        lda #0
        bra result
:       cmp #0
        bne result
        lda #$ff
result: sta disk_status
        bit $c08b
        bit $c08b
        cld
        ldx #0
:       pla
        sta $80,x
        inx
        cpx #$1a
        bne :-
        lda disk_status
        plp
        ldx #0
        rts
.pushseg
.segment "DATA"
disk_status: .byte 0
.popseg

; Les colonnes paires sont en AUX. La pile et la page zéro restent MAIN.
.export _plot,_scroll
_flush: rts                     ; écriture vidéo immédiate
; Reset both halves of Apple80 without touching the ROM screen holes.
; Use the same row table as plot and scroll. RAMWRT starts in MAIN.
.export _clearVideo
_clearVideo:
        lda _serial
        beq :+
        lda #12
        jmp _serput
:       stz _pos
        stz _pos+1
        php
        sei
        ldx #46
@row:   lda rows,x
        sta $72
        lda rows+1,x
        sta $73
        ldy #39
        lda #$a0
@pair:  sta ($72),y
        stz $c005
        sta ($72),y
        stz $c004
        dey
        bpl @pair
        dex
        dex
        bpl @row
        plp
        rts
_plot:  php
        sei
        pha
        ldx #0
        ldy _pos+1
        lda _pos
        ; Subtract 240 (three rows) until only the low byte is
        ; left. Adding 16 carries precisely when Y need not drop.
@next:  cpy #0
        beq @tail
        clc
        adc #16
        bcs :+
        dey
:       pha
        txa
        clc
        adc #6
        tax
        pla
        bra @next
@tail:  cmp #80
        bcc @found
        sbc #80
        inx
        inx
        bra @tail
@found: lsr
        tay
        lda rows,x
        sta $72
        lda rows+1,x
        sta $73
        pla
        bcs :+
        stz $c005
:       sta ($72),y
        stz $c004
        plp
        rts
; 80STORE limite le basculement à la page texte. Préserver les trous ROM.
_scroll:
        php
        sei
        stz $c001
        stz $c055
        jsr half
        stz $c054
        jsr half
        stz $c000
        plp
        rts
half:   ldx #0
@row:   lda rows,x
        sta $72
        lda rows+1,x
        sta $73
        ldy #39
        cpx #46
        beq @last
        inx
        inx
        lda rows,x
        sta $70
        lda rows+1,x
        sta $71
:       lda ($70),y
        sta ($72),y
        dey
        bpl :-
        bra @row
@last:  lda #$a0
:       sta ($72),y
        dey
        bpl :-
        rts
rows:
.repeat 24,I
        .word $400+(I .mod 8)*128+(I/8)*40
.endrepeat

; Marquage destructif de $6000 AUX, puis lecture en ordre croissant.
; Les alias renvoient le numéro du dernier écrivain. Banque vidéo restaurée.
.segment "EARLY"
_banks:
        ; Exécuter le lecteur en Language Card. Une banque absente
        ; ne doit jamais fournir les opcodes du détecteur.
        bit $c08b
        bit $c08b
        ldx #endread-readcode-1
:       lda readcode,x
        sta $d000,x
        dex
        bpl :-
        ldx #0
mark:   stx $c073
        stz $c005
        stx $6000
        lda #$a5
        sta $6001
        stz $c004
        inx
        cpx #64
        bne mark
        ; Le dernier alias de la banque video peut etre un numero non nul.
        ; Marquer le selecteur 0 en dernier pour le reserver au cache et a la video.
        stz $c073
        stz $c005
        stz $6000
        stz $c004
        ldx #0
        ldy #0
scan:   stx $c073
        jsr $d000
        inx
        cpx #64
        bne scan
        stz $c073
        bit $c08b
        ldx #copyend-copycode-1
:       lda copycode,x
        sta $d040,x
        dex
        bpl :-
        ldx #cacheEnd-cacheStart-1
:       lda cacheStart,x
        sta $d0e0,x
        dex
        bpl :-
        ldx #gate_end-gate-1
:       lda gate,x
        sta $d080,x
        dex
        bpl :-
        tya
        ldx #0
        rts
readcode:
        stz $c003
        cpx $6000
        bne back
        lda $6001
        cmp #$a5
        bne back
        txa
        sta _bankmap,y
        iny
back:   stz $c002
        rts
endread:

; Interface des binaires natifs, chargés à $8000.
.import __MEMGATE_LOAD__, __MEMGATE_SIZE__
_install:
        ; The boot stub has returned. Keep the disk entry at $0880 intact.
        ldx #<__MEMGATE_SIZE__
:       lda __MEMGATE_LOAD__-1,x
        sta $07ff,x
        dex
        bne :-
        ldx #endapi-api-1
:       lda api,x
        sta $0300,x
        dex
        bpl :-
        rts
api:    jmp safe_emit
        jmp suspend
        jmp terminate
        jmp safe_read
        jmp safe_write
endapi:
.segment "CODE"
; Une interruption ne doit jamais couper le runtime C du noyau.
.macro protected_call target
        php
        sei
        cld
        jsr target
        plp
        rts
.endmacro
safe_emit:  protected_call _emit
safe_read:  protected_call _getbyte
safe_write: protected_call _channel
.export _ticks
.pushseg
.segment "DATA"
_ticks: .word 0
.popseg
.export _irqTotal
.pushseg
.segment "DATA"
_irqTotal: .dword 0
.popseg


; Sauvegarder la pile C du noyau. Chaque tâche garde A,X,Y,P et sa pile.
.segment "CODE"
_run:   sei
        tsx
        stx kernel_sp
        ; Only bytes above SP are live. IRQs stay masked here.
        inx
:       lda $0100,x
        sta $0900,x
        inx
        bne :-
        bit $c08b
        bit $c08b
        jmp run_dispatch
.segment "GUARD"
run_dispatch:
        lda _runBank
        beq ordinary
        ; Copier la fenêtre système avant de rendre la main au programme.
        sta $c073
        stz $c005
        ldx #0
:       lda $9f00,x
        sta $9f00,x
        inx
        bne :-
        stz $c004
        lda #<banktrap
        sta $fffe
        lda #>banktrap
        sta $ffff
        bra vector_ok
ordinary:
        lda #<trap
        sta $fffe
        lda #>trap
        sta $ffff
vector_ok:
        ; A non-relocated MP1 task can run its window in the high
        ; half of its own process bank. Zero selects the main fallback.
        .import _swapLimit, _leases
        ldx _pid
        inx
        stz $9f0e
        cpx _swapLimit
        bcs :+
        lda _bankmap,x
        sta $9f0e
:
        ldx #$3f
:       lda $9f40,x
        sta $20,x
        dex
        bpl :-
.if TIMER = 2
        .import _pid
        ldx _pid
        lda $031e,x           ; Clock.quantum[pid], 0 = tranche normale
        bne :+
        lda #64
        ldx kind
        cpx #4
        bne :+
        ldx mouseHz
        cpx #50
        bne :+
        lda #60
:       sta slice
.elseif TIMER = 1
        ; Option pour VIA 6522 dédié en $C400, T1 en mode monocoup.
        stz $c40b
        lda #$c0
        sta $c40e
        lda #$00
        sta $c404
        lda #$40
        sta $c405
.endif
        ; Copy SP+1..$ff, then wrap to the eight guard bytes.
        ; A damaged guard in a suspended image must survive restoration.
        lda $9f00
        beq first
        ldx $9f01
        txs
        inx
:       lda $9e00,x
        sta $0100,x
        inx
        cpx #8
        bne :-
        ; Livrer un signal avant de restaurer les registres interrompus.
        lda $9f08
        beq :+
        stz $9f08
        jsr user_handler
: 
        ply
        plx
        pla
        plp
        rts
user_handler: jmp ($9f09)
first:  ldx #7
        lda #$a5
:       sta $0100,x
        dex
        bpl :-
        txs
.if TIMER = 2
        lda running
        beq :+
        cli
:
.elseif TIMER = 1
        cli
.endif
        lda _runBank
        beq :+
        jmp bankfirst
:       jmp $8000
suspend:
        php
        sei
        pha
        phx
        phy
        tsx
        stx $9f01
        ldx #$3f
:       lda $20,x
        sta $9f40,x
        dex
        bpl :-
        tsx
        inx
:       lda $0100,x
        sta $9e00,x
        inx
        cpx #8
        bne :-
        lda #1
        bra finish
terminate:
        sei
        lda #0
finish: sta $9f00
        ; Sample actual hardware stack depth at the trap boundary.
        tsx
        txa
        eor #$ff
        ldx _pid
        ldy _native,x
        beq :+
        ldy _mapped,x
        bne :+
        cmp $9dfa
        bcc :+
        sta $9dfa
:       cmp $e0fb
        bcc :+
        sta $e0fb
:       ldx #7
        lda #$a5
stackTest:
        cmp $0100,x
        bne stackFault
        dex
        bpl stackTest
        bra stackOk
stackFault:
        inc $e0fa
        lda #1
        sta $9f00
        lda #60
        sta $9f02
        lda #11
        sta $e0f3
        bra notExit
stackOk:
        ; Count exiting images with outstanding ordinary allocations.
        lda $9f00
        beq exiting
        lda $9f02
        cmp #60
        bne notExit
exiting:
        ldx _pid
        lda _native,x
        beq notExit
        lda _mapped,x
        bne notExit
        lda $9df3
        ora $9df2
        beq notExit
        lda #1                  ; inspect live blocks before discarding the image
        sta $e0f3
        lda $9f00
        bne notExit
        inc $9f00
        lda #60
        sta $9f02
        stz $9f04
notExit:
.if TIMER = 2
        jsr setvector
.elseif TIMER = 1
        lda #$40
        sta $c40e
        bit $c404
.endif
        bit $c08b
        cld
        ldx kernel_sp
        inx
:       lda $0900,x
        sta $0100,x
        inx
        bne :-
        ldx kernel_sp
        txs
.if TIMER = 2
        lda running
        beq :+
        cli
:
.endif
        rts
kernel_sp: .byte 0

 ; Copie de deux pages. Le lecteur est en Language Card pour
; conserver les mêmes instructions après le basculement RAMRD.
.export _moveblock, _bankmap
.segment "BSS"
_bankmap: .res 64
.segment "CODE"
_moveblock:
        ; A VFS callback running in AUX0 needs the session page map.
        bit $c013
        bpl :+
        jmp $b800
:
        php
        sei
        sta $c073
        ; Select RAMRD for reads and RAMWRT for writes. Switch only
        ; after entering the always-visible Language Card code.
        ldx #3
        ldy $74
        dey
        beq :+
        inx
        inx
:       jsr $d040
        stz $c073
        plp
        rts
.segment "COPYBOOT"
copycode:
        ldy #0
        stz $c000,x
        ldx #2
copyLoop = $d040+(*-copycode)
loop:   .repeat 8
        lda ($70),y
        sta ($72),y
        iny
        .endrepeat
        bne loop
        inc $71
        inc $73
        dex
        bne loop
        stz $c002
        stz $c004
        rts
copyend:
.assert copyend-copycode <= $40, error, "bank switch code overlaps BRK gate"
.segment "CODE"
; Vecteur BRK en RAM Language Card pendant la tâche uniquement.
; BRK suivi du numéro système, voir README. IRQ matérielle avec TIMER=1.
.if TIMER = 2
.pushseg
.segment "DATA"
slice:  .byte 0
.popseg
.endif
trap:
        pha
        phx
        phy
        tsx
        lda $0104,x
        and #$10
        bne software
.if TIMER = 2
        jsr timerAck
        bcc quick_return
        clc
        lda _irqTotal
        adc stepSize
        sta _irqTotal
        bcc :+
.else
        inc _irqTotal
        bne :+
.endif
        inc _irqTotal+1
        bne :+
        inc _irqTotal+2
        bne :+
        inc _irqTotal+3
:
.if TIMER = 2
        lda slice
        sec
        sbc stepSize
        bcs :+
        lda #0
:       sta slice
        ldx kind
        cpx #4
        beq mouseTick
        and #15
        bne quick_return
mouseTick:
        inc _ticks
        bne :+
        inc _ticks+1
:       lda slice
        beq irqYield
quick_return:
        ply
        plx
        pla
        rti
.elseif TIMER = 1
        bit $c404
        inc _ticks
        bne yield_trap
        inc _ticks+1
.endif
        irqYield: jmp yield_trap
software:
        lda $0105,x
        sta $74
        lda $0106,x
        sta $75
        lda $74
        bne :+
        dec $75
:       dec $74
        lda ($74)
    cmp #20
    beq fastPid
    cmp #64
    beq fastLimit
    cmp #24
    beq fastUid
    cmp #66
    beq fastParent
    cmp #47
    beq fastGid
    cmp #6
    beq fastClose
    jmp dispatch
fastPid:                               ; @quickPid
; %bb.0:
	ldx	_pid
	lda	890,x
	bra fastReturn
fastLimit:                             ; @quickLimit
; %bb.0:
	lda	_maxproc
	; retour direct

.import _owners, _suDepth, _identities
fastReturn:
    sta $9f03
    tsx
    sta $0103,x
    ply
    plx
    pla
    rti
fastUid:                               ; @quickUid
; %bb.0:
	lda	_pid
	cmp	#32
	bcs	fastBB4_2
; %bb.1:
	asl
	asl
	asl
	tax
	ldy	_owners,x
	sty	40832
	ldy	_owners+1,x
	sty	40833
	ldy	_owners+5,x
	sty	40708
	lda	_owners+4,x
	bra fastReturn
fastBB4_2:
	lda	#24
	jmp dispatch
fastParent:                            ; @quickParent
; %bb.0:
	ldx	_pid
	bne	fastBB2_3
; %bb.1:
	ldx	_tasks+1
	bne	fastBB2_3
; %bb.2:
	lda	973
	bra fastReturn
fastBB2_3:
	lda	#66
	jmp dispatch
fastClose:                             ; @quickClose
; %bb.0:
	ldx	40708
	cpx	#8
	bcc	fastBB3_2
; %bb.1:
	lda	#255
	bra fastReturn
fastBB3_2:
	lda	#6
	jmp dispatch
fastGid:                               ; @quickGid
; %bb.0:
	ldx	_suDepth
	bne	fastBB5_6
; %bb.1:
	ldx	_pid
	cpx	#32
	bcs	fastBB5_6
; %bb.2:
	ldx	#7
	; première copie
fastBB5_3:                                ;   in Loop: Header=BB5_4 Depth=1
	lda	_identities+36,x
	sta	40834,x
	dex
fastBB5_4:                                ; =>This Inner Loop Header: Depth=1
	bpl	fastBB5_3
; %bb.5:
	lda	_pid
	asl
	asl
	asl
	tax
	ldy	_owners+2,x
	sty	40832
	ldy	_owners+3,x
	sty	40833
	ldy	_owners+7,x
	sty	40708
	lda	_owners+6,x
	jmp fastReturn
fastBB5_6:
	lda	#47
	jmp dispatch

dispatch:
        cmp #1
        beq terminate_trap
        cmp #0
        beq yield_trap
        sta $9f02
yield_trap:
        lda $68fb
        beq ordinarySuspend
        ; Let the scheduler decide if an AUX0 yield needs a spill.
        lda $9f02
        beq noService
        stz waiting
        cmp #2                  ; a sole BRK32 parent can hand AUX0 to its child
        beq noService
        cmp #91                 ; supervisor reservation, checked by keepGuest
        beq noService
        cmp #4                  ; candidate local console write
        beq noService
        jsr $8500
noService:
        jsr suspend
        lda $68fb
        bne suspended
        jsr $8503
        bra suspended
ordinarySuspend:
        jsr suspend
suspended:
        ply
        plx
        pla
        pha
        lda $9f02
        beq normal
        stz $9f02
        pla
        lda $9f03
        bra return_user
normal: pla
return_user:
        pha
        lda _runBank
        beq :+
        pla
        jmp bankreturn
:       pla
        rti
terminate_trap:
        jmp terminate

; Passerelle fixe de la Language Card. Seuls les programmes relogeable
; coopératifs utilisant BRK ont accès à ce mode. Pile et ZP restent MAIN.
.import _runBank
gate:
bankfirst = $d080 + (* - gate)
        stz $c005
        stz $c003
        jmp $8000
bankreturn = $d080 + (* - gate)
        stz $c005
        stz $c003
        rti
banktrap = $d080 + (* - gate)
        pha
        phx
        phy
        tsx
        lda $0105,x
        sta $74
        lda $0106,x
        sta $75
        lda $74
        bne :+
        dec $75
:       dec $74
        lda ($74)
        pha
        ; RAMRD encore auxiliaire, RAMWRT principale.
        stz $c004
        ldx #0
:       lda $9f00,x
        sta $9f00,x
        inx
        bne :-
        stz $c002
        stz $c073
        pla
        jmp dispatch
        .res 80-(*-gate),$ea
; Enter AUX0 from main RAM. No access to main code until RAMRD is reset.
        php
        sei
        stz $c073
        stz $c003
        jsr $8800
        stz $c002
        plp
        rts
gate_end:
.assert gate_end-gate <= $60, error, "bank gate overlaps cache copy"
.segment "COPYBOOT"
cacheStart:
; Only mask IRQs for one page. During the copy RAMRD selects AUX,
; RAMWRT stays main, and the execution bank in the Language Card
; remains visible. Restore bank zero before allowing interrupts.
cachePage = $d0e0
        ; Share the eight-byte loop without lengthening the one-page
        ; IRQ critical section. copyLoop advances both pointers.
        php
        sei
        sta $c073
        phx
        stz $72
        lda $71
        sta $73
        ldx #1
        ldy #0
        stz $c003
        jsr copyLoop
        plx
        stz $c073
        plp
        rts
cacheEnd:
.assert cacheEnd-cacheStart <= $20,error,"cache copy overflow"
.assert copyend-copycode <= $40, error, "copie trop longue"
.segment "CODE"

; La seconde banque D000-DFFF est reservee au module CLOCK.
; Aucun pointeur de la banque du shell ne doit traverser cet appel.
.segment "CODE"
.macro bridge public, body
        .export public
        .import body
public: bit $c083
        bit $c083
        jsr body
        bit $c08b
        bit $c08b
        rts
.endmacro
.segment "EARLY"
bridge _cards, _scanHardware
bridge _clockInit, _initBody
.segment "CODE"
.segment "MEMGATE"
bridge _sampleClock, _sampleBody
bridge _stamp, _stampBody
.segment "CODE"
; Share the two bank switches across the eight resident entry points.
; The extra JSR returns before calling the body. The caller's stack and
; AX arguments therefore have the same layout as with the inline bridge.
clockEnter:
        bit $c083
        bit $c083
        rts
.macro residentBridge public, body
        .export public
        .import body
public: jsr clockEnter
        jsr body
        jmp clockExit
.endmacro
residentBridge _timedCall, _timedBody
residentBridge _expired, _expiredBody
residentBridge _bankHeader, _bankHeaderBody
residentBridge _relocate, _relocBody
residentBridge _newpipe, _pipeBody
residentBridge _duplicate, _duplicateBody
residentBridge _attach, _attachBody
residentBridge _detach, _detachBody
clockExit:
        bit $c08b
        bit $c08b
        rts
.segment "EARLY"
.export _loadClock
.import __RTCIO_LOAD__
.import __MOUSEIO_LOAD__, __MOUSEIO_SIZE__
_loadClock:
        ; Fin libre du chargeur, apres la signature BSD6.
        ldx #<__MOUSEIO_SIZE__
:       lda __MOUSEIO_LOAD__-1,x
        sta $08a3,x
        dex
        bne :-
        ; Copy the resident I/O routines before reusing the INIT overlay.
        ldx #0
:       lda __RTCIO_LOAD__,x
        sta $7800,x
        lda __RTCIO_LOAD__+$100,x
        sta $7900,x
        .repeat 3,I
        lda __FD_LOAD__+I*$100,x
        sta $7a00+I*$100,x
        .endrepeat
        inx
        bne :-
        bit $c083
        bit $c083
        ldx #0
:       .repeat 16,I
        lda $8600+I*$100,x
        sta $d000+I*$100,x
        .endrepeat
        inx
        bne :-
        bit $c08b
        bit $c08b
        rts
; Les offsets suivent la structure Clock de clock.h.
.segment "CODE"
running = $310
idle = $311
syscount = $312
idlecount = $316
.export _latch
_latch: php
        sei
        ldx #3
:       lda actual,x
        sta $03ea,x
        lda _irqTotal,x
        sta $36e,x
        lda syscount,x
        sta $372,x
        lda idlecount,x
        sta $376,x
        dex
        bpl :-
        plp
        rts
.if TIMER = 2
kind = $2ed
stepSize = $2ee
viaSlot = $2ef
pairs = $2f7
tested = $2f8
passed = $2f9
foreign = $2fa

; L'IRQ est partagée. Seul le drapeau du pilote choisi vaut un tick.
mouseSlot = $2fb
mouseHz = $2fc
prefer = $2fd
actual = $3e6
fraction = $3ee
mousePort = $3ef
timerAck:
        jsr sourceAck
        bcc rejected
        inc actual
        bne rejected
        inc actual+1
        bne rejected
        inc actual+2
        bne rejected
        inc actual+3
rejected:rts
sourceAck:
        lda kind
        cmp #4
        beq mouseAck
        cmp #2
        beq viaAck
        bcs tcAck
piaFlag:lda $c0c1
        bpl unknown
piaAck: bit $c0c0
        sec
        rts
viaAck: lda $c10d
        and #$40
        beq unknown
viaLow: bit $c104
        sec
        rts
tcAck:  lda $c0c0
        and #$20
        beq unknown
tcClear:bit $c0c8
tcRead: bit $c0c0
        sec
        rts
; Uniquement VBL. Une IRQ de mouvement ne compte jamais comme tick.
mouseAck:
        phy
        lda #$20
        jsr mouseExchange
        ply
        bcc unknown
        and #8
        beq unknown
        ; Bresenham : 1024 = 17*60+4 ou 20*50+24.
        lda mouseHz
        cmp #50
        beq palStep
        ldx #17
        lda #4
        bra addPhase
palStep:ldx #20
        lda #24
addPhase:
        clc
        adc fraction
        cmp mouseHz
        bcc savePhase
        sbc mouseHz
        inx
savePhase:
        sta fraction
        stx stepSize
        sec
        rts
unknown:inc foreign
        clc
        rts
setvector:
        lda #<kernelirq
        sta $fffe
        lda #>kernelirq
        sta $ffff
        rts
kernelirq:
        pha
        phx
        jsr timerAck
        bcc doneirq
        ldx #0
        lda idle
        beq :+
        ldx #4
:       clc
        lda syscount,x
        adc stepSize
        sta syscount,x
        bcc doneirq
        inc syscount+1,x
        bne doneirq
        inc syscount+2,x
        bne doneirq
        inc syscount+3,x
doneirq:plx
        pla
        rti
.endif

.if TIMER = 2
.segment "INIT"
.export _enableClock
_enableClock:
        sei
        jsr setvector
        stz fraction
        stz viaSlot
        stz tested
        stz passed
        stz foreign
        stz kind
        lda #1
        sta stepSize
        ldx $2a2
        stx piaAck+1
        stx tcAck+1
        stx tcRead+1
        inx
        stx piaFlag+1
        txa
        clc
        adc #7
        sta tcClear+1
        lda prefer
        beq scanVIA
        cmp #2
        beq scanVIA
        jmp afterVIA
scanVIA:
        ; Préférer T1 à 128 Hz. Essayer les paires par slot croissant.
        ldx #1
scanPair:
        lda bits,x
        and pairs
        beq nextPair
        stx viaSlot
        txa
        ora #$c0
        sta viaAck+2
        sta viaLow+2
        sta readACR+2
        sta writeACR+2
        sta loadLo+2
        sta loadHi+2
        sta setIER+2
        sta stopIER+2
        sta restoreACR+2
        ; Select VIA 1 without changing the sound card mode.
        lda bits,x
        and $2f6             ; base VIA present in compatible mode
        ldx #0
        cmp #0
        bne :+
        ldx #$10             ; native Phasor
:       txa
        ora #$0d
        sta viaAck+1
        txa
        ora #4
        sta viaLow+1
        lda #2
        sta kind
        lda #8
        sta stepSize
readACR:lda $c10b,x
        pha
        ora #$40
writeACR:sta $c10b,x
        lda #<7988      ; 1022727 / 128 - 2
loadLo: sta $c104,x
        lda #>7988
loadHi: sta $c105,x
        lda #$c0
setIER: sta $c10e,x
        jsr qualify
        pla
        bcc :+
        jmp activate
:       pha
        lda viaLow+1
        and #$10
        tax
        lda #$40
stopIER:sta $c10e,x
        pla
restoreACR:sta $c10b,x
        ldx viaSlot
nextPair:
        inx
        cpx #8
        beq :+
        jmp scanPair
:
        stz viaSlot
afterVIA:
        lda prefer
        beq tryTC
        cmp #3
        bne tryMouse
tryTC:  lda $2a1
        cmp #2
        bne tryMouse
        lda #3
        sta kind
        lda #16
        sta stepSize
        ldx $2a2
        jsr armTC
        jsr qualify
        bcs activate
        ldx $2a2
        stz $c000,x
tryMouse:
        lda prefer
        beq checkMouse
        cmp #4
        bne checkPIA
checkMouse:
        lda mouseSlot
        beq checkPIA
        jsr initMouse
        bcs activate
checkPIA:
        lda prefer
        cmp #2
        bcs noTimer
        lda $2a1
        cmp #1
        bne noTimer
tryPIA: sta kind
        sta stepSize
        ldx $2a2
        lda #5
        sta $c001,x
        jsr qualify
        bcs activate
        ldx $2a2
        lda #4
        sta $c001,x
noTimer:stz kind
        lda #1
        sta stepSize
        stz syscount
        rts
activate:
        lda #1
        sta running
        cli
        rts
; Exiger trois interruptions acquittées avant toute attente bloquante.
qualify:
        ldx kind
        lda bits,x
        tsb tested
        stz syscount
        ldx #3
:       stz actual,x
        dex
        bpl :-
        lda stepSize
        asl
        adc stepSize
        ldy #0
        ldx #0
        cli
:       cmp syscount
        bcc pulseOK
        beq pulseOK
        dex
        bne :-
        dey
        bne :-
        sei
        clc
        rts
pulseOK:     sei
        ldx kind
        lda bits,x
        tsb passed
        sec
        rts
; PIA 6821. PB1..3 restent sur la page 0 de la ROM.
; Les quatre phases de transfert ont chacune un délai borné.
initMouse:
        asl
        asl
        asl
        asl
        ora #$80
        sta mousePort
        tax
        stz $c003,x
        lda #$3e
        sta $c002,x
        lda #4
        sta $c003,x
        stz $c002,x
        sta kind
        lda #16
        tsb tested
        lda #17
        sta stepSize
        lda #$90
        ldy mouseHz
        cpy #50
        bne :+
        inc
:       jsr mouseWrite
        bcc mouseOff
        lda #$50
        jsr mouseExchange
        bcc mouseOff
        lda #$50       ; deuxième phase INIT, ROM 341-0270-C
        jsr mouseWrite
        bcc mouseOff
        lda #8
        jsr mouseWrite
        bcc mouseOff
        jsr qualify
        bcs mouseReady
mouseOff:
        lda #0
        jsr mouseWrite
        clc
mouseReady:
        rts
bits:   .byte 1,2,4,8,16,32,64,128
.segment "MOUSEIO"
mouseWrite:
        ldx mousePort
        pha
        ldy #0
:       lda $c002,x
        bpl sendMouse
        dey
        bne :-
        pla
        clc
        rts
sendMouse:
        stz $c001,x
        lda #255
        sta $c000,x
        lda #4
        sta $c001,x
        pla
        sta $c000,x
        lda #32
        sta $c002,x
        ldy #0
:       lda $c002,x
        bmi written
        dey
        bne :-
        clc
        bra dropStrobe
written:sec
dropStrobe:
        stz $c002,x
        rts
mouseExchange:
        jsr mouseWrite
        bcc dropStrobe
        stz $c001,x
        stz $c000,x
        lda #4
        sta $c001,x
        ldy #0
:       lda $c002,x
        asl
        bpl :+
        jmp mouseRead
:
        dey
        bne :-
        clc
        rts
.segment "CODE"
mouseRead:
        lda $c000,x
        pha
        lda #16
        sta $c002,x
        ldy #0
:       lda $c002,x
        asl
        bpl received
        dey
        bne :-
        clc
        bra releaseMouse
received:sec
releaseMouse:
        pla
        stz $c002,x
        rts
.segment "RTCIO"
.export _readSerialClock
digits = $02a4
pattern: .byte $c5,$3a,$a3,$5c,$c5,$3a,$a3,$5c
_readSerialClock:
        php
        sei
        lda $02a1
        cmp #3
        bne thunder
        ; IIe internal C3 ROM. Restore the caller's slot-3 mapping.
        lda $c017
        pha
        sta $c00a
        bit $c304
        ldx #0
keybyte:
        lda pattern,x
        ldy #8
keybit: lsr
        bcc zeroBit
        bit $c301
        bra nextBit
zeroBit:bit $c300
nextBit:dey
        bne keybit
        inx
        cpx #8
        bne keybyte
        ldx #0
nscByte:ldy #8
nscBit: lda $c304
        lsr
        ror digits,x
        dey
        bne nscBit
        inx
        cpx #8
        bne nscByte
        bit $cfff
        ; DS1216 accepts 12h (bit 7, PM bit 5) or 24h BCD.
        lda digits+3
        bpl hourDone
        and #$1f
        cmp #$12
        bne :+
        lda #0
:       bit digits+3
        ldx digits+3
        pha
        txa
        and #$20
        beq :+
        pla
        sed
        clc
        adc #$12
        cld
        pha
:       pla
        sta digits+3
hourDone:
        pla
        bpl decode
        sta $c00b
        bra decode
thunder:
        ; uPD1990A: latch time, enter shift mode, read 40 bits LSB first.
        ldx $02a2
        ldy #5
:       lda pulses-1,y
        sta $c000,x
        dey
        bne :-
        ldy #0
tcByte: lda #8
        sta $02ac
tcBit:  lda $c000,x
        asl
        lda digits+1,y
        ror
        sta digits+1,y
        lda #10
        sta $c000,x
        lda #8
        sta $c000,x
        dec $02ac
        bne tcBit
        iny
        cpy #5
        bne tcByte
        stz $c000,x
        lda kind
        cmp #3
        bne :+
        jsr armTC
:       lda digits+5
        lsr
        lsr
        lsr
        lsr
        sta $02af
decode: ldx #7
convert:lda digits,x
        and #15
        cmp #10
        bcs invalidBCD
        sta $02ad
        lda digits,x
        lsr
        lsr
        lsr
        lsr
        cmp #10
        bcs invalidBCD
        asl
        sta $02ae
        asl
        asl
        adc $02ae
        adc $02ad
        bra converted
invalidBCD: lda #255
converted:sta digits,x
        dex
        bne convert
        lda $02a1
        cmp #2
        bne doneClock
        lda digits+4
        sta digits+5
        lda $02af
        sta digits+6
        lda $02f4
        sta digits+7
doneClock:plp
        rts
armTC:  lda #$20
        sta $c000,x
        ora #4
        sta $c000,x
        lda #$40
        sta $c000,x
        rts
pulses: .byte 8,12,8,28,24
.endif
.include "disk2.inc"
.include "wide.inc"

; Avant le swap, réutiliser le test d'échéance en banque CLOCK.
; Les alarmes doivent rester examinées pendant un sleep. Le BRK
; restauré consommera lui-même l'échéance au réveil.
.segment "PROC"
.export _sleepPending
.import _pid
.import _front, _sink, _output
.segment "PROCEX"
_sleepPending:
        ; La capture du shell est globale. Suspendre les autres sorties
        ; pendant la redirection de la commande de premier plan.
        lda _front
        beq examineWake
        dec
        cmp _pid
        beq examineWake
        lda _sink+1
        ora _output
        ora _output+1
        beq examineWake
        rts
examineWake:
        jmp checkDelay
.segment "CODE"
checkDelay:
        lda _pid
        asl
        tax
        lda $0200,x
        ora $0201,x
        beq awake
        lda $7080,x
        ora $7081,x
        bne awake
        lda $0200,x
        pha
        lda $0201,x
        pha
        lda #35
        sta $9f02
        stz $9f04
        jsr _timedCall
        tay
        lda _pid
        asl
        tax
        pla
        sta $0201,x
        pla
        sta $0200,x
        tya
        rts
awake:  lda #0
        rts

; Secondary inode handles: 01vvvvii iiiiiiii. The root and devices
; keep their original numbers. All VFS entry points restore the context.
.segment "CODE"
.export _decodeVolume, _enterVolume
.import _end2, _mountIno, _mountedPro
_decodeVolume:
        stz _second
        cpx #$40
        bcc plainHandle
        pha
        txa
        and #3
        pha
        txa
        lsr
        lsr
        and #15
        tay
        jsr selectVolume
        plx
        pla
plainHandle:
        rts
_enterVolume:
        ldy #30
:       cmp $e070,y
        bne nextMount
        pha
        txa
        cmp $e071,y
        beq foundMount
        pla
nextMount:
        dey
        dey
        bpl :-
        rts
foundMount:
        pla
        tya
        lsr
        tay
        jsr selectVolume
        lda #2
        ldx #0
        rts
selectVolume:
        sty $e0f0
        lda $e0d0,y
        cmp #3
        bne :+
        lda #0
:       sta _mountedPro
        lda $e0e0,y
        sta $02c7
        lda #128
        sta _second
        tya
        asl
        tay
        lda $e070,y
        sta _mountIno
        lda $e071,y
        sta _mountIno+1
        lda $e090,y
        sta _end2
        lda $e091,y
        sta _end2+1
        rts

; BRK 70 runs outside the user window. Reload PROC before returning to
; its dispatcher. Never execute a partially restored process scheduler.
.segment "MEMGATE"
.import _swapStart, _memoryBody, _io, pusha, pushax, __MEMORY_SIZE__
.export _memoryGate
_memoryGate:
        jmp dispatchHeap
overlayCall:
        lda #126                ; slot 4, six 21-block modules before swap
        jsr selector
        beq failedLoad
        jsr _memoryBody
        lda #0
        bra restoreProc
failedLoad:
        lda #255
restoreProc:
        pha
retryProc:
        lda #42                 ; PROC, slot 8
        jsr selector
        beq retryProc           ; resume only after a complete reload
        pla
        ldx #0
        rts
; Native heap operations can run without replacing PROC. The slow
; implementation also handles C4 reclamation and invalid contexts.
.segment "CODE"
.import _native, _mapped, _tasks
dispatchHeap:
        lda $9f04
        cmp #6
        bcs slow
        ldx _pid
        lda _native,x
        beq slow
        lda _mapped,x
        bne slow
        lda $e0f2
        beq :+
        jsr overlayCall         ; recover the heap code borrowed by C4
        lda $e0f2
        bne recoveryFailed

:       tsx
        stx heapSP
        ldx _pid
        stz $9f1a
        stz $9f1b
        stz $6b                ; no old block selected
        lda $9df1              ; zero on first use
        jmp heapEntry
slow:   jmp overlayCall
recoveryFailed:
        lda #255
        rts
heapSP: .byte 0
.segment "MEMGATE"
diskExchange:
        txa
        lsr
        tax
        stx blocksLeft
        lda #$a0
        sta pageHi
nextBlock:
        lda #1
        jsr pusha
        sec
        lda _swapStart
        sbc distance
        ldx _swapStart+1
        bcs :+
        dex
:       jsr pushax
        lda #0
        ldx pageHi
        jsr _io
        cmp #0
        beq doneBlock
        dec distance
        inc pageHi
        inc pageHi
        dec blocksLeft
        bne nextBlock
doneBlock:
        cmp #0
        rts
distance: .byte 0
pageHi: .byte 0
blocksLeft: .byte 0

.import __XMEM_SIZE__, __CACHEGATE_LOAD__, __CACHEGATE_SIZE__
.export _installSelector, _cacheReady, _memoryBlocks
localBlocks = (__MEMORY_SIZE__+511)/512
allBlocks = (__MEMORY_SIZE__+__XMEM_SIZE__+511)/512
.segment "EARLY"
_memoryBlocks: .byte <allBlocks
_installSelector:
        ldx #<__CACHEGATE_SIZE__
:       lda __CACHEGATE_LOAD__-1,x
        sta $cfff,x
        dex
        bne :-
        rts

; LC bank 2 stays visible while RAMRD maps the source. RAMWRT remains
; main. The shared copy loop resets both soft switches before returning.
.segment "CACHEGATE"
selector:
        sta distance
        ldy #3
        cmp #126
        beq :+
        iny
:       ldx #<(2*localBlocks)
        lda $9f04
        cmp #6
        bcc choose
        ldx #<(2*allBlocks)
        cpy #3
        beq choose
        ldx #24                 ; code and scratch only through $B7FF
choose:
_cacheReady = * + 1
        lda #0                  ; set to 1 after successful preload
        bne cached
        jmp diskExchange
cached:
        lda _bankmap,y
        sta $74
        stz $70
        lda #$a0
        sta $71
nextPage:
        lda $74
        jsr cachePage
        dex
        bne nextPage
        lda #1
        rts
.include "heap.inc"

; A report replaces only the first eight scheduler blocks. Enter from
; the kernel stack, after the BRK or IRQ context has been saved.
.segment "CODE"
.export _faultReport
.import _faultBody
_faultReport:
        lda #105
        sta distance
        ldx #16
        jsr diskExchange
        beq unavailable
        jsr _faultBody
        bra restore
unavailable:
        lda #6                  ; fail closed if the reporter cannot load
restore:
        pha
        ldx #16
        jmp diskRestore

; Slot 7 contains infrequent process services. Scratch through $B7FF
; belongs to this overlay. The lease check also borrows three blocks above $B7FF.
.segment "CODE"
.export _extraCall,_extraReady
.import _extraBody

.import _mapProgramBank,__MPMAP_SIZE__
.assert __MPMAP_SIZE__ <= 512, lderror, "MP1 mapping exceeds one block"
_extraCall:
        pha
_extraReady = * + 1
        lda #0
        beq diskServices
        ; AUX $B200..$BFFF -> MAIN $A000..$ADFF
        stz $70
        stz $72
        lda #$b2
        sta $71
        lda #$a0
        sta $73
        lda #1
        sta $74
        jsr cacheServices
        pla
        cmp #81
        bne fullServices
mapOnly:
        jsr _mapProgramBank
mapReturn:
        pha
        ldx #2
        bra checkRestore
fullServices:
        pha
:       jsr cacheServices
        lda $71
        cmp #$c0
        bne :-
        bra runServices
cacheServices:
        lda _bankmap+3
        jmp _moveblock
diskServices:
        lda #63
        sta distance
        ; BRK 81 only borrows the first block, just as on RAMWorks.
        pla
        cmp #81
        bne fullDisk
        ldx #2
        jsr diskExchange
        bne mapOnly
        lda #255
        bra mapReturn
fullDisk:
        pha
        ldx #14
        jsr diskExchange
        beq extraFailed
runServices:
        pla
        jsr _extraBody
        bra extraRestore
extraFailed:
        pla
        lda #255
extraRestore:
        pha
        ldx #24
        lda $9f02
        cmp #60
        beq restoreFull
        cmp #75                 ; exec vectors occupy $bb00..$bd9f
        beq restoreFull
        lda $9f04
        cmp #10
        bne :+
restoreFull:
        ldx #30
:
checkRestore:
        lda _cacheReady
        beq diskRestore
restoreCached:
        ldy #4
        jsr cached
        bra extraDone
diskRestore:
        phx
        lda #42
        sta distance
        jsr diskExchange
        plx
        cmp #0
        beq diskRestore
extraDone:
        pla
        ldx #0
        rts
.segment "CODE"
.include "terminal.inc"
.include "dirscan.inc"
.include "transfer65.inc"

; Command search for foreground commands, scheduled processes and pipes.
; The final variable slot is outside GUARD and holds PATH= plus at most
; 42 bytes. Keep the candidate on the C stack, never in the I/O window.
.segment "CODE"
.import _vars, _fs, subysp, addysp, pushax, popax, jmpvec
.importzp sp, ptr1
.export _findCommand
.proc _findCommand
path = _vars + 23*48 + 5
        jsr pushax
        sta ptr1
        stx ptr1+1
        ldy #0
scan:   lda (ptr1),y
        beq search
        cmp #'/'
        beq exact
        iny
        cpy #15
        bne scan
exact:  jsr popax
        jmp lookup
search: ldy #60
        jsr subysp
        ldx #0
next:   ldy #0
prefix: lda path,x
        beq append
        inx
        cmp #':'
        beq append
        sta (sp),y
        iny
        bra prefix
append: cpy #0
        beq fallback
        lda #'/'
        sta (sp),y
        iny
        phx
        phy
        ldy #60
        lda (sp),y
        sta ptr1
        iny
        lda (sp),y
        sta ptr1+1
        ply
copy:   lda (ptr1)
        sta (sp),y
        beq test
        iny
        inc ptr1
        bne copy
        inc ptr1+1
        bra copy
test:   lda sp
        ldx sp+1
        jsr lookup
        ply
        cpx #0
        bne done
        cmp #0
        bne done
        tya
        tax
        bra next
fallback:
        ldy #60
        jsr addysp
        bra exact
done:   ldy #62
        jmp addysp
lookup: pha
        lda _fs
        sta ptr1
        lda _fs+1
        sta ptr1+1
        ldy #2
        lda (ptr1),y
        sta jmpvec+1
        iny
        lda (ptr1),y
        sta jmpvec+2
        pla
        jmp jmpvec
.endproc

; Match an entire shell name before switching the parser overlay.
; fastcall passes the input pointer in A/X. Return its matched length.
.segment "DIAG"
.export _shellName
.proc _shellName
        sta ptr1
        stx ptr1+1
        ldx #0
again:  ldy #0
check:  lda names,x
        beq endword
        cmp (ptr1),y
        bne skip
        inx
        iny
        bra check
endword:
        lda (ptr1),y
        beq found
        cmp #' '
        beq found
skip:   lda names,x
        inx
        cmp #0
        bne skip
        lda names,x
        bne again
        rts
found:  tya
        rts
.segment "RODATA"
names:  .byte "bash",0,"bash-1.14.7",0,0
.endproc

; Check process states without 16-bit multiplication on each iteration.
; The process ABI puts state at offset zero. The C build checks the stride.
.segment "CODE"
.import _maxproc
.export _groupPresent
_groupPresent:
        lda #<_tasks
        sta ptr1
        lda #>_tasks
        sta ptr1+1
        ldx _maxproc
        jmp scan_group
.segment "DIAG"
scan_group:
        lda (ptr1)
        bne found_group
        clc
        lda ptr1
        adc #39
        sta ptr1
        bcc :+
        inc ptr1+1
:       dex
        bne scan_group
        txa
        rts
found_group:
        rts

; Consume the child's RAMWorks reservation during fork. Other tasks
; inherit only the native code bit, never their parent's heap ownership.
.segment "PROCEX"
.export _forkFlags
_forkFlags:
        tax
        lda _native,x
        and #$30
        beq ordinaryFlags
        lsr
        lsr
        lsr
        ora #65
        sta $70
        lda _native,x
        and #$cf
        sta _native,x
        ; Preserve the BRK32 lease class in a forked guest.
        and #8
        ora $70
        rts
ordinaryFlags:
        lda _native,x
        and #1
        rts

; Bits 1-2 encode a live guest. Bits 4-5 hold a reservation until fork.
; ProcessStrideCheck in process.c guards the stride used by this scan.
.segment "POSIX"
.export _reserveGuest
.import _tasks, _maxproc
_reserveGuest:
        ldx _pid
        lda _native,x
        and #$cf
        sta _native,x
        and #64
        beq noGuest
        lda #2
        sta candidate
retrySlot:
        lda #<_tasks
        sta taskState+1
        lda #>_tasks
        sta taskState+2
        ldx #0
scanSlot:
        lda _native,x
        and #64
        beq advanceSlot
taskState:
        lda $ffff
        beq advanceSlot
        cmp #2
        beq advanceSlot
        lda _native,x
        and #6
        cmp candidate
        beq occupied
        lda _native,x
        lsr
        lsr
        lsr
        and #6
        cmp candidate
        beq occupied
advanceSlot:
        clc
        lda taskState+1
        adc #39
        sta taskState+1
        bcc :+
        inc taskState+2
:       inx
        cpx _maxproc
        bcc scanSlot
        ldx candidate
        lda _bankmap+35,x
        sta $9f80
        lda _bankmap+36,x
        sta $9f81
        txa
        asl
        asl
        asl
        ldx _pid
        ora _native,x
        sta _native,x
        lda #0
        rts
occupied:
        inc candidate
        inc candidate
        lda candidate
        cmp #8
        bcc retrySlot
noGuest:lda #255
        rts
candidate: .byte 0

; Drop the shared lease only after the last GNU process leaves.
.segment "PROC"
.export _releaseGuest
.proc _releaseGuest
        stz waiting
        tax
        lda _native,x
        and #64
        beq done
        lda _native,x
        and #8
        beq gnu
        lda _native,x
        jsr drop
        jmp releaseBank
done:   rts
.segment "CODE"
releaseBank:
        lda _native,x
        lsr
        lsr
        lsr
        and #6
        beq :+
        jsr drop
:       lda #1
        sta _native,x
        rts
.segment "CODE"
drop:   and #6
        lsr
        tay
        lda #0
        sta _leases+1,y
        rts
.segment "PROC"
gnu:    lda #1
        sta _native,x
        ldx #34
scan:   lda _native,x
        and #64
        bne complete
        dex
        bpl scan
        lda #64
        sta _maxproc
complete: rts
.endproc

.include "swap65.inc"
.include "v7fast.inc"

.include "shellswap.inc"
