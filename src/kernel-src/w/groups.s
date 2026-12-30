.segment "PROCEX"
; Copier les 4 groupes de identities[suDepth].extra, sans multiplication.
_copyGroups:
    lda #<(_identities+36)
    sta ptr1
    lda #>(_identities+36)
    sta ptr1+1
    ldx _suDepth
    beq copy
nextid:
    clc
    lda ptr1
    adc #44
    sta ptr1
    bcc :+
    inc ptr1+1
:   dex
    bne nextid
copy:
    ldy #7
:   lda (ptr1),y
    sta $9f82,y
    dey
    bpl :-
    rts
