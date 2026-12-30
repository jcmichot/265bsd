; Trame privée V7. Aucun appel récursif de map ou transfer.
.segment "BSS"
saved5: .res 3
idx5: .res 2
node5: .res 2
grow5: .res 1
depth: .res 1
pos5: .res 1
block5: .res 2
left5: .res 2
data5: .res 2
off5: .res 4
ino5: .res 2
put5: .res 1
done5: .res 2
; transfer est seul à modifier la correspondance courante.
blk5 = _hotBlock
slot5: .res 2
count5: .res 2
; Les contrôles de taille précèdent tout appel de map.
remain5 = idx5
.segment "CODE"
.proc _map
    sta grow5
    ldy #3
:   lda (sp),y
    sta idx5,y
    dey
    bpl :-
    jsr map5
    jmp incsp4
.endproc
.proc _transfer
    sta put5
    ldy #9
:   lda (sp),y
    sta left5,y
    dey
    bpl :-
    jsr transfer5
    ldy #10
    jmp addysp
.endproc
; Convertir les 13 adresses V7 en profondeur et index relatif.
locate5:
    lda idx5
    ldx idx5+1
    jsr _addressOffset
    sta pos5
    ; _addressOffset rend X nul pour les quatre profondeurs.
    cmp #43
    bcc ready5
    inx
    cmp #43
    beq single5
    inx
    cmp #46
    beq double5
    inx
    lda idx5+1
    sbc #$40
    sta idx5+1
double5:
    lda #138
    bra subtract5
single5:
    lda #10
subtract5:
    sta tmp1
    lda idx5
    sec
    sbc tmp1
    sta idx5
    bcs ready5
    dec idx5+1
ready5:
    stx depth
    jsr ptr5
    lda (ptr1),y
    sta block5
    iny
    lda (ptr1),y
    sta block5+1
    ora block5
    rts
ptr5:
    lda node5
    sta ptr1
    lda node5+1
    sta ptr1+1
    ldy pos5
    rts
allocate5:
    jsr _allocblk
    sta block5
    stx block5+1
    jsr ptr5
    lda block5
    sta (ptr1),y
    iny
    txa
    sta (ptr1),y
    ora block5
    rts
depth5:
    lda depth
    rts
descend5:
    lda block5
    ldx block5+1
    jsr pushax
    dec depth
    lda idx5
    ldx depth
    beq mask5
    ldx idx5+1
    asl
    txa
    ldx depth
    dex
    beq :+
    .repeat 6
    lsr
    .endrepeat
    bra mask5
:   rol
mask5:
    and #127
    jsr pusha0
    lda grow5
    jsr _indirect
    sta block5
    stx block5+1
    ora block5+1
    rts
valid5:
    lda block5
    ldx block5+1
    ldy _second
    bne secondary5
    cmp #2
    txa
    sbc #4
    bcc zero5
    lda block5
    cmp _end
    txa
    sbc _end+1
    bra result5
secondary5:
    cmp #3
    txa
    sbc #0
    bcc zero5
    lda block5
    cmp _end2
    txa
    sbc _end2+1
result5:
    bcs zero5
    lda block5
    rts
zero5:
    ldx #0
    txa
    rts
; Cache en lecture sur la racine uniquement. Garder la clé après une
; écriture complètement validée, jamais pendant une modification.
load5:
    lda _second
    ora _noCache
    bne miss5
    lda ino5
    ora ino5+1
    beq no5
    lda _hotIno
    cmp ino5
    bne miss5
    lda _hotIno+1
    cmp ino5+1
    bne miss5
    lda put5
    beq yes5
    stz _hotIno
    stz _hotIno+1
    bra yes5
miss5:
    stz _hotIno
    stz _hotIno+1
    lda #255
    sta _hotIndex+1
    lda #0
    jsr disk5
    tax
    beq no5
    lda put5
    bne yes5
retain5:
    lda _second
    ora _noCache
    bne yes5
    lda ino5
    sta _hotIno
    lda ino5+1
    sta _hotIno+1
yes5:
    lda #1
    rts
no5:
    lda #0
    rts
disk5:
    pha
    lda ino5
    ldx ino5+1
    jsr pushax
    jsr pushNode5
    pla
    jmp _inode
pushNode5:
    lda #<_hotNode
    ldx #>_hotNode
    jmp pushax
permission5:
    pha
    jsr pushNode5
    pla
    jmp _allowed
directory5:
    lda _hotNode+1
    and #$40
    rts
; Transformer la taille PDP en octets restants, contrôler les deux bornes.
range5:
    sec
    ldx #0
:   txa
    eor #2
    tay
    lda _hotNode+8,y
    sbc off5,x
    sta remain5,x
    inx
    txa
    eor #4
    bne :-
    bcc no5
    lda #0
    cmp _hotNode+10
    lda #$84
    sbc _hotNode+11
    lda #$fc
    sbc _hotNode+8
    lda #1
    sbc _hotNode+9
    bcc no5
rtsOk5:
    lda #1
    rts
clip5:
    lda remain5+2
    ora remain5+3
    bne rtsOk5
    lda left5
    cmp remain5
    lda left5+1
    sbc remain5+1
    bcc rtsOk5
    lda remain5
    sta left5
    lda remain5+1
    sta left5+1
    rts
; Calculer la fin de la requête et le dernier secteur occupé.
room5:
    clc
    ldx #0
:   lda left5,x
    adc off5,x
    sta remain5,x
    inx
    txa
    eor #2
    bne :-
    lda off5+2
    adc #0
    sta remain5+2
    lda off5+3
    adc #0
    sta remain5+3
    lda #0
    cmp remain5
    lda #$84
    sbc remain5+1
    lda #$fc
    sbc remain5+2
    lda #1
    sbc remain5+3
    bcc fail5
    lda _super+421
    bne rtsOk5
    lda _super+420
    cmp #4
    jcs rtsOk5
    ; arrondir la taille au prochain secteur et comparer
    lda _hotNode+10
    cmp #1
    lda _hotNode+11
    adc #1
    and #$fe
    sta tmp1
    lda _hotNode+8
    adc #0
    sta tmp2
    lda _hotNode+9
    adc #0
    sta tmp3
    lda #0
    cmp remain5
    lda tmp1
    sbc remain5+1
    lda tmp2
    sbc remain5+2
    lda tmp3
    sbc remain5+3
    jcs rtsOk5
fail5:
    lda #0
    rts
; Comparer offset et taille, C=1 en fin de fichier ou au-delà.
eof5:
    lda off5
    cmp _hotNode+10
    lda off5+1
    sbc _hotNode+11
    lda off5+2
    sbc _hotNode+8
    lda off5+3
    sbc _hotNode+9
    rts
fresh5:
    lda put5
    beq old5
    lda off5+1
    and #1
    ora off5
    bne old5
    jmp eof5
old5:
    clc
    rts
prepare5:
    lda off5+1
    and #1
    sta tmp1
    lda #0
    sec
    sbc off5
    sta count5
    lda #2
    sbc tmp1
    sta count5+1
    ldx left5
    cpx count5
    lda left5+1
    tay
    sbc count5+1
    bcs :+
    stx count5
    sty count5+1
:   lda _hotNode+51
    cmp #2
    bne ok5
    jsr directory5
    bne ok5
    jsr fresh5
    bcc ok5
    lda _poolSize
    cmp _poolUsed
    bne ok5
    lda _poolSize+1
    cmp _poolUsed+1
    jeq fail5
ok5:
    lda #1
    rts
mapping5:
    lda off5+3
    lsr
    lda off5+2
    ror
    sta idx5+1
    lda off5+1
    ror
    sta idx5
    ldx _hotIno
    bne :+
    ldx _hotIno+1
    beq lookup5
:   cmp _hotIndex
    bne lookup5
    lda idx5+1
    cmp _hotIndex+1
    bne lookup5
    bra ok5
lookup5:
    lda idx5
    sta _hotIndex
    lda idx5+1
    sta _hotIndex+1
    lda #<_hotNode
    sta node5
    lda #>_hotNode
    sta node5+1
    lda put5
    sta grow5
    jsr map5
    sta _hotBlock
    stx _hotBlock+1
mapped5:
    ora blk5+1
    bne ok5
    ldx #255
    stx _hotIndex+1
    tax
    rts
temporary5:
    stz slot5
    stz slot5+1
    lda _second
    jne ok5
    lda _hotNode+51
    beq ok5
    jsr directory5
    jne ok5
    jsr pushBlock5
    jsr fresh5
    lda #1
    adc #0
    jsr _tempSlot
    sta slot5
    stx slot5+1
    ora slot5+1
    jne ok5
    lda _hotNode+51
    eor #2
    rts
pushBlock5:
    lda blk5
    ldx blk5+1
    jmp pushax
full5:
    lda count5+1
    lsr
    rts
page5:
    jsr pusha
    lda slot5
    ldx slot5+1
    jmp _tempPage
stream5:
    lda #1
    jsr pusha
    jsr pushBlock5
    lda data5
    ldx data5+1
    jmp _streamRead
; Le tampon V7 est aligné sur 256 octets par le placement actuel
; (base $6900, alignement effectif de 256 octets).
copy5:
    lda data5
    sta ptr1
    lda data5+1
    sta ptr1+1
    lda off5
    sta ptr2
    lda off5+1
    and #1
    clc
    adc #>_cache
    sta ptr2+1
    lda put5
    bne copyReady5
    ldx #1
:   lda ptr1,x
    ldy ptr2,x
    sty ptr1,x
    sta ptr2,x
    dex
    bpl :-
copyReady5:
    ldx count5+1
    ldy #0
    cpx #0
    beq :++
:   lda (ptr1),y
    sta (ptr2),y
    iny
    bne :-
    inc ptr1+1
    inc ptr2+1
    dex
    bne :-
:   cpy count5
    beq :++
:   lda (ptr1),y
    sta (ptr2),y
    iny
    cpy count5
    bne :-
:   rts
addCount5:
    clc
    lda left5,x
    adc count5
    sta left5,x
    lda left5+1,x
    adc count5+1
    sta left5+1,x
    rts
advance5:
    ldx #data5-left5
    jsr addCount5
    ldx #done5-left5
    jsr addCount5
    ldx #off5-left5
    jsr addCount5
    bcc :+
    inc off5+2
    bne :+
    inc off5+3
:   sec
    lda left5
    sbc count5
    sta left5
    lda left5+1
    sbc count5+1
    sta left5+1
    rts
commit5:
    lda _hotNode+1
    and #$f3
    sta _hotNode+1
    jsr eof5
    bcc :++
    ldx #3
:   txa
    eor #2
    tay
    lda off5,x
    sta _hotNode+8,y
    dex
    bpl :-
:   lda #1
    jsr disk5
    tax
    beq :+
    jmp retain5
:   rts
