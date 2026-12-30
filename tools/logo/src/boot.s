; 2.65BSD 0.27.34, Apple //e Enhanced. Bloc zéro ProDOS à $0800.
; Deux entrées possibles : ROM SmartPort ou pont MAME de la distribution.
; Les données RLE du logo restent des données. Seul le bloc zéro est exécuté
; avant le noyau. La table de blocs est remplie par la préparation du disque.
.setcpu "65C02"
.segment "CODE"
src = $06
dst = $08
sum = $0a
start:  .byte 1
        sei
        cld
        stz $c000               ; 80STORE désactivé
        stz $c002               ; lectures en MAIN
        stz $c004               ; écritures en MAIN
        stz $c008               ; pile et page zéro en MAIN
        bit $c051               ; TEXTE
        bit $c054               ; page 1
.ifdef MAME
        lda #$cc                ; L pendant l'attente de block.lua
        sta $0400
        lda #$70
        sta $43
        stz $42
        stz $44
        stz $47
wait:   jsr entry
        bcs wait
.else
        stx unit
        txa
        lsr
        lsr
        lsr
        lsr
        ora #$c0
        sta entry+2
        sta lookup+2
lookup: lda $c0ff
        sta entry+1
.endif
        jsr splash
; Les blocs du noyau qui recouvriraient la page 1 sont détournés vers
; $7000..$8fff. Le reste du noyau est chargé directement à sa place.
kernel: lda dest
        cmp #$20
        bcc direct
        cmp #$40
        bcs direct
        adc #$50                ; C=0 après le second CMP
direct: sta $45
        lda block
        sta $46
        lda #4
        sta $47
        jsr read
        bcs failure
        inc dest
        inc dest
        inc block
        dec count
        bne kernel
        jmp finish
failure:
        bit $c051
        lda #$c5                ; E si la lecture du noyau a échoué
        sta $0400
        bra failure

read:   lda #1
        sta $42
        lda unit
        sta $43
        stz $44
        jmp entry

; Ce contrat à adresses fixes est utilisé par le noyau et par block.lua.
.res $80-(*-start),0
.ifdef MAME
entry:  jmp transfer
unit:   .byte $70
.else
entry:  jmp $ffff
unit:   .byte 0
.endif
dest:   .byte $10
block:  .byte 2
count:  .byte 44                ; gabarit, nombre ajuste par install.py
.ifdef MAME
transfer:
        lda #$28
        sta $02fe
        lda #$b6
        sta $02ff
        lda $02fe
        cmp #1
        rts
.endif
.res $a0-(*-start),0
.ifdef MAME
        .byte "BSD6"
.else
        .byte "LOGO"            ; ne pas activer les extensions du pont Lua
.endif

; Un logo illisible ou modifié ne doit pas bloquer le démarrage.
splash: lda $c000
        cmp #$9b                ; Échap dès l'entrée
        bne fetch
        bit $c010
        rts
fetch:  ldx index
        lda sectors,x
        sta $46
        lda sectors+1,x
        sta $47
        txa
        ora #$80                ; $8000 puis $8200, etc.
        sta $45
        jsr read
        bcs skip
        inc index
        inc index
        lda index
        cmp pages
        bcc fetch

; Somme des octets sur 16 bits, bourrage inclus, avant tout décodage.
        cld
        stz sum
        stz sum+1
        stz src
        lda #$80
        sta src+1
        ldx pages
        ldy #0
add:    lda (src),y
        clc
        adc sum
        sta sum
        bcc :+
        inc sum+1
:       iny
        bne add
        inc src+1
        dex
        bne add
        lda sum
        cmp check
        bne skip
        lda sum+1
        cmp check+1
        bne skip
        lda #$80
        sta src+1
        stz dst
        stz $c07e               ; IOUDIS, accès à AN3 sur //e
        bit $c05f
        stz $c00c
        lda color
        beq main
        stz $c005               ; RAMWRT vers AUX, code lu en MAIN
        jsr unpack
        stz $c004
        stz $c00d               ; 80COL
        bit $c05e               ; double haute résolution
main:   jsr unpack
        bit $c057
        bit $c052
        bit $c050               ; révéler seulement l'image terminée
        inc visible
skip:   rts

; RLE par banque. Valeur 0..127 littérale, sinon compte puis valeur.
; La sortie est bornée à 8192 octets. La page zéro reste en MAIN.
unpack: lda #$20
        sta dst+1
        ldy #0
token:  ldx #1
        jsr get
        bpl store
        and #$7f
        tax
        jsr get
store:  sta (dst),y
        iny
        bne more
        inc dst+1
        bit dst+1               ; bit 6 à 1 en atteignant $4000
        bvs done
more:   dex
        bne store
        bra token
done:   rts
get:    lda src+1
        cmp #$a0                ; aucun accès aux E/S en cas de flux invalide
        bcs zero
        lda (src)
        inc src
        bne got
        inc src+1
got:    ora #0                  ; rétablir N sur l'octet lu
        rts
zero:   lda #0
        rts

; Attendre un nombre réglable de trames. Échap écourte l'affichage.
; Le compteur de garde évite une attente infinie sans balayage vidéo.
finish: lda visible
        beq restore
        ldy frames
        beq restore
frame:  ldx #0
        stz sum
        lda $c000
        cmp #$9b
        beq escape
active: bit $c019
        bmi blank
        jsr timeout
        bne active
        bra restore
blank:  bit $c019
        bpl next
        jsr timeout
        bne blank
        bra restore
next:   dey
        bne frame
        bra restore
timeout:
        inx
        bne :+
        inc sum
:       rts
escape: bit $c010
restore:
        bit $c051
        bit $c05f
        bit $c056
        stz $c00c               ; startup() active lui-même 80COL
        ldy #0
copy:   lda $7000,y
target: sta $2000,y
        iny
        bne copy
        inc copy+2
        inc target+2
        lda target+2
        cmp #$40
        bne copy
        jmp $1000
index:  .byte 0
visible:.byte 0
.res $1e0-(*-start),0
pages:  .byte 0                 ; deux pages de 256 octets par secteur
color:  .byte 1
frames: .byte 60
check:  .word 0
sectors:.res 2*13,0
        .byte 0
