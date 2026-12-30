; Autotest sur le 65C02. Sortie OK seulement après comparaison des résultats.
.setcpu "65C02"
.segment "CODE"
arg = $9f04
count = $9f05
data = $9f80
.macro call n
        brk
        .byte n
.endmacro
.macro check n
        cmp #n
        beq :+
        jmp fail
:
.endmacro
.macro close fd
        lda fd
        sta arg
        call 6
        check 0
.endmacro
        ; Le premier enfant transmet 384 octets par un tube de 128.
        call 20
        sta parentPid
        call 42
        check 3
        sta rd
        lda arg
        sta wr
        call 2
        cmp #0
        bne :+
        jmp child
:       sta firstPid
        close wr
        lda #3
        sta rounds
read:   lda rd
        sta arg
        lda #128
        sta count
        call 3
        check 128
        ldx #127
:       txa
        cmp data,x
        bne fail
        dex
        bpl :-
        dec rounds
        bne read
        call 3
        check 0
        call 7
        cmp firstPid
        bne fail
        close rd
        jmp signals
fail:   lda #'?'
        jsr $0300
        call 1
child:  call 66
        cmp parentPid
        bne fail
        close rd
        ldx #127
:       txa
        sta data,x
        dex
        bpl :-
        lda wr
        sta arg
        lda #128
        sta count
        lda #3
        sta rounds
:       call 4
        cmp #128
        bne fail
        dec rounds
        bne :-
        call 1
signals:
        ; Remplir tous les emplacements disponibles. Suspendre, reprendre et terminer chacun.
        lda #2
        sta rounds
more:   call 2
        cmp #0
        bne :+
        ; Un enfant arrêté reste dans la table sans recopier son image
        ; à chaque tour pendant le remplissage des 64 emplacements.
        call 20
        sta arg
        lda #17
        sta count
        call 37
spin:   call 0
        bra spin
:       cmp #255
        beq fail
        ldx rounds
        sta children,x
        inc rounds
        lda rounds
        call 64
        cmp rounds
        bcs more
        call 2
        check 255
kill:   dec rounds
        ldx rounds
        lda children,x
        sta arg
        lda #17
        sta count
        call 37
        check 0
        lda #18
        sta count
        call 37
        check 0
        lda #15
        sta count
        call 37
        check 0
        call 7
        ldx rounds
        cmp children,x
        beq :+
        jmp fail
:       lda arg
        check 143
        lda rounds
        cmp #2
        bne kill
        ; dup partage la position sur le fichier motd.
        ldx #9
:       lda filename,x
        sta $9f10,x
        dex
        bpl :-
        stz arg
        call 5
        check 3
        sta arg
        call 41
        check 4
        lda #1
        sta count
        call 3
        check 1
        lda data
        check 'W'
        inc arg
        call 3
        check 1
        lda data
        check 'e'
        ; Repositionnement absolu sur le deuxième mot.
        lda #8
        sta data
        stz data+1
        stz data+2
        stz data+3
        call 19
        check 0
        call 3
        check 1
        lda data
        check 't'
        lda #'O'
        jsr $0300
        lda #'K'
        jsr $0300
        call 1
filename: .asciiz "/etc/motd"
rd:     .byte 0
wr:     .byte 0
rounds: .byte 0
firstPid: .byte 0
parentPid: .byte 0
; Le premier test est terminé. Réutiliser ses instructions comme table.
children = $8000
