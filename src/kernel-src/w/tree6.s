; V7 est sérialisé. L'allocation peut écraser le cache du parent, mais
; ne doit pas toucher les paramètres conservés par indirect.
.segment "BSS"
fresh6:  .res 2
link6:   .res 2
grow6:   .res 1
.segment "CODE"
candidate6:
    lda _super+7
    bne bad6
    lda _super+6
    beq bad6
    cmp #51
    bcs bad6
    asl
    asl
    tay
    lda _super+420
    ora _super+421
    beq bad6
    lda _super+6,y
    sta fresh6
    ldx _super+7,y
    stx fresh6+1
valid6:
    cmp _first
    pha
    txa
    sbc _first+1
    pla
    bcc bad6
    cmp _end
    txa
    sbc _end+1
    bcs bad6
good6:
    lda #1
    rts
bad6:
    lda #0
    rts
refill6:
    lda _super+6
    cmp #1
    beq :+
    dec _super+6
    bra good6
:   lda fresh6
    ldx fresh6+1
    jsr _readblk
    tax
    beq bad6
    lda _cache+1
    bne bad6
    lda _cache
    cmp #51
    bcs bad6
    ; Copie des 202 octets du groupe libre, compteur non signé.
    ldx #0
:   lda _cache,x
    sta _super+6,x
    inx
    cpx #202
    bne :-
    bra good6
consume6:
    lda _super+420
    bne :+
    dec _super+421
:   dec _super+420
    rts
clear6:
    ldx #0
:   stz _cache,x
    stz _cache+256,x
    inx
    bne :-
    lda fresh6
    sta _cached
    lda fresh6+1
    sta _cached+1
    rts

; Trame cc65 [index, bloc parent]. Le mot bas est à 4*i+2.
.proc _indirect
    sta grow6
    jsr indirect6
    jmp incsp4
.endproc
parentRead6:
    ldy #3
    jsr ldaxysp
    jmp _readblk
entry6:
    lda (sp)
    asl
    asl
    tay
    lda #>_cache
    adc #0
    sta ptr1+1
    lda #2
    sta ptr1
    rts
loadParent6:
    ldy #3
    jsr ldaxysp
    ldy _second
    beq root6
    ldy _writing
    bne root6
    cpx #0
    bne reload6
    cmp #3
    bcc invalidParent6
    bra reload6
root6:
    jsr valid6
    tax
    beq parentFail6
reload6:
    jsr parentRead6
    tax
    beq parentFail6
    jsr entry6
    lda (ptr1),y
    sta link6
    iny
    lda (ptr1),y
    sta link6+1
    lda #1
    rts
invalidParent6:
    lda #0
parentFail6:
    rts
install6:
    jsr parentRead6
    tax
    beq parentFail6
    jsr entry6
    lda link6
    sta (ptr1),y
    iny
    lda link6+1
    sta (ptr1),y
    jmp _syncblk

; Trame récursive [index, profondeur, bloc]. Relire le parent après
; chaque fils non nul seulement. Un trou n'a pas modifié le tampon.
.proc _freeTree
    jsr pusha
    jsr decsp1
    jsr freeTree6
    ldx #0
    jmp incsp4
.endproc
empty6:
    ldy #2
    lda (sp),y
    iny
    ora (sp),y
    beq :+
    lda #0
    rts
:   lda #1
    rts
hasChildren6:
    ldy #1
    lda (sp),y
    dec
    rts
releaseRoot6:
    ldy #3
    jsr ldaxysp
    jmp _release
scan6:
    lda #0
next6:
    sta (sp)
    jsr parentRead6
    tax
    beq treeFail6
hole6:
    jsr entry6
    lda (ptr1),y
    iny
    ora (ptr1),y
    bne child6
    lda (sp)
    inc
    sta (sp)
    bpl hole6
treeOK6:
    lda #1
    rts
child6:
    lda (ptr1),y
    tax
    dey
    lda (ptr1),y
    jsr pushax
    ldy #3
    lda (sp),y
    dec
    jsr _freeTree
    tax
    beq treeFail6
    lda (sp)
    inc
    bpl next6
    bra treeOK6
treeFail6:
    rts
