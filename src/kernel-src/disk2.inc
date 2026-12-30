; Disk II, 16 secteurs, lecture seule. La ROM identifie la carte.
; Le code résident ne dépend pas du slot. $7d00..7dff est temporaire.
.import __FD_LOAD__
.export _fdLookup
.segment "FD"
fdmask = $02c6
fdpos = $02c8
base = $60
unitno = $61
goal = $62
sector = $63
phase = $64
budget = $65
waitlo = $66
waithi = $67
field = $68
 .import __LOWBITS_START__
lowbits = __LOWBITS_START__
inverse = __LOWBITS_START__          ; indices $80..$ff

; cc65 fastcall, nom sans /dev/. Rejeter les suffixes et slots absents.
_fdLookup:
        sta $60
        stx $61
        ldy #0
        lda ($60),y
        cmp #'f'
        bne absent
        ldy #1
        lda ($60),y
        cmp #'d'
        bne absent
        iny
        lda ($60),y
        cmp #'s'
        bne absent
        iny
        lda ($60),y
        sec
        sbc #'1'
        cmp #7
        bcs absent
        tax
        lda masks,x
        bit fdmask
        beq absent
        iny
        lda ($60),y
        cmp #'d'
        bne absent
        ldy #6
        lda ($60),y
        bne absent
        dey
        lda ($60),y
        sec
        sbc #'1'
        cmp #2
        bcs absent
        sta $62
        txa
        asl
        adc $62
        adc #12
        ldx #$80
        rts
absent: lda #0
        tax
        rts
masks:  .byte 2,4,8,16,32,64,128

selectDisk:
        lda _second
        cmp #64
        bcc other
        cmp #78
        bcc floppy
other:  jmp $0880
floppy: and #15
        sta unitno
        lda $42
        cmp #1
        bne invalid
        lda $47
        cmp #1
        bcc valid
        bne invalid
        lda $46
        cmp #24
        bcc valid
invalid:lda #$27
        sec
        rts
valid:  lda $47
        lsr
        lda $46
        ror
        lsr
        lsr
        sta goal
        lda $46
        and #3
        asl
        asl
        sta sector
        lda $46
        and #4
        beq :+
        inc sector
:
        lda unitno
        lsr
        inc
        asl
        asl
        asl
        asl
        sta base
        tax
        lda $c08e,x
        lda unitno
        and #1
        clc
        adc base
        tay
        lda $c08a,y
        lda $c089,x
        ; Table inverse GCR, $ff pour un symbole illégal.
        ldy #128
        lda #255
:       sta inverse,y
        iny
        bne :-
        ldx #63
:       ldy gcr,x
        txa
        sta inverse,y
        dex
        bpl :-
        ldy unitno
        lda fdpos,y
        cmp #255
        bne known
        lda #72
        sta phase
:       jsr backward
        lda phase
        bne :-
known:  lda fdpos,y
        cmp #255
        bne :+
        lda #0
:       sta phase
        asl goal
seek:   lda phase
        cmp goal
        beq fdready
        bcc advance
        jsr backward
        bra seek
advance:inc phase
        jsr step
        bra seek
fdready:  sta fdpos,y
        lsr goal
        jsr readSector
        bcs stop
        inc $45
        inc sector
        inc sector
        jsr readSector
stop:   ldx base
        lda $c088,x
        bcc ok
        ldy unitno
        lda #255
        sta fdpos,y
        lda #$27
        sec
        rts
ok:     lda #0
        rts

; Un demi-pas, phases 0..3, temporisation pour la mécanique.
backward:
        dec phase
step:   lda phase
        and #3
        asl
        ora base
        tax
        lda $c081,x
        ldx #6
:       phx
        txa
        ora base
        tax
        lda $c080,x
        plx
        dex
        dex
        bpl :-
        ldx #6
:       lda #0
:       dec
        bne :-
        dex
        bne :--
        rts

; Toutes les attentes sont bornées, même sans disque.
readSector:
        tsx
        stx savedStack
        ldx base
        lda #80
        sta budget
retry:  dec budget
        beq timeout
        stz waitlo
        lda #64
        sta waithi
fdscan:   jsr nibble
        cmp #$d5
        bne fdscan
        jsr nibble
        cmp #$aa
        bne fdscan
        jsr nibble
        cmp #$96
        bne fdscan
        ldy #0
address:
        jsr nibble
        sec
        rol
        sta field,y
        jsr nibble
        and field,y
        sta field,y
        iny
        cpy #4
        bne address
        lda field+1
        cmp goal
        bne retry
        lda field+2
        cmp sector
        bne retry
        eor goal
        eor field
        cmp field+3
        bne retry
        ldy #24
:       jsr nibble
        cmp #$d5
        beq data
        dey
        bne :-
        bra retry
timeout:ldx savedStack
        txs
        sec
        rts
savedStack: .byte 0
nibble: dec waitlo
        bne :+
        dec waithi
        beq timeout
:       lda $c08c,x
        bpl nibble
        rts
data:   jsr nibble
        cmp #$aa
        bne retry
        jsr nibble
        cmp #$ad
        bne retry
        ; Collecter les symboles avant le décodage 6+2.
        ldy #0
:       lda $c08c,x
        bmi :+
        dec waitlo
        bne :-
        dec waithi
        beq timeout
        bra :-
:       sta lowbits,y
        iny
        cpy #86
        bne :--
        ldy #0
:       lda $c08c,x
        bmi :+
        dec waitlo
        bne :-
        dec waithi
        beq timeout
        bra :-
:       sta ($44),y
        iny
        bne :--
        jsr nibble
        sta field
        ldy #0
        lda #0
:       ldx lowbits,y
        eor inverse,x
        bmi timeout
        sta lowbits,y
        iny
        cpy #86
        bne :-
        ldy #0
:       tax
        lda ($44),y
        phx
        tax
        pla
        eor inverse,x
        bmi timeout
        sta ($44),y
        iny
        bne :-
        ldx field
        eor inverse,x
        bne corrupt
        ldx #0
:       lda ($44),y
        lsr lowbits,x
        rol
        lsr lowbits,x
        rol
        sta ($44),y
        inx
        cpx #86
        bne :+
        ldx #0
:       iny
        bne :--
        clc
        rts
corrupt:sec
        rts
gcr:
    .byte $96, $97, $9a, $9b, $9d, $9e, $9f, $a6
    .byte $a7, $ab, $ac, $ad, $ae, $af, $b2, $b3
    .byte $b4, $b5, $b6, $b7, $b9, $ba, $bb, $bc
    .byte $bd, $be, $bf, $cb, $cd, $ce, $cf, $d3
    .byte $d6, $d7, $d9, $da, $db, $dc, $dd, $de
    .byte $df, $e5, $e6, $e7, $e9, $ea, $eb, $ec
    .byte $ed, $ee, $ef, $f2, $f3, $f4, $f5, $f6
    .byte $f7, $f9, $fa, $fb, $fc, $fd, $fe, $ff
