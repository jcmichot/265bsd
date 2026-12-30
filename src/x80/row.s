; Apple //e 80 colonnes. Une seule ligne temporaire, hors du texte de vi.
; Écrire uniquement les octets modifiés. Les trous vidéo restent intacts.
.setcpu "65C02"
.export _showRow, _emptyRow, _textRow
.importzp ptr1
line = $7240
.segment "CODE"
_emptyRow:
        lda #$a0
        ldx $e063
:       dex
        sta line,x
        bne :-
        rts

; AX pointe sur une ligne terminée par LF ou NUL. Retourner la position
; suivante, y compris après un NUL (le code C contrôle la fin du texte).
_textRow:
        sta ptr1
        stx ptr1+1
        ldy #0
@read:  lda (ptr1),y
        beq @end
        cmp #10
        beq @end
        cpy $e063
        bcs @skip
        cmp #9
        bne :+
        lda #32
:       ora #128
        sta line,y
@skip:  iny
        bne @read
        inc ptr1+1
        ; La suite de cette ligne dépasse la fenêtre visible.
:       lda (ptr1),y
        beq @end
        cmp #10
        beq @end
        iny
        bne :-
        inc ptr1+1
        bra :-
@end:   tya
        sec
        adc ptr1
        ldx ptr1+1
        bcc :+
        inx
:       rts

; 80STORE restreint PAGE2 à la mémoire vidéo texte. Restaurer la banque
; principale avant de réautoriser les IRQ et avant le retour à l'appelant.
_showRow:
        cmp $e064
        bcs @done
        ldx $e062
        beq @apple
        ldx #3
        ldy #0
        jsr $d0d0
        ; VT100 erase-to-end avoids transmitting trailing blanks at 9600.
        ldy $e063
        lda $e062
        cmp #2
        bcc @length
@trim:  lda line-1,y
        cmp #$a0
        bne @length
        dey
        bne @trim
@length:sty ptr1
        ldy #0
        cpy ptr1
        beq @tail
@out:   phy
        lda line,y
        ldx #4
        jsr $d0d0
        ply
        iny
        cpy ptr1
        bcc @out
@tail:  cpy $e063
        bcs @done
        ldx #5
        jmp $d0d0
@apple:
        asl
        tax
        lda rows,x
        sta ptr1
        lda rows+1,x
        sta ptr1+1
        php
        sei
        stz $c001
        stz $c055
        ldx #0
        jsr half
        stz $c054
        ldx #1
        jsr half
        stz $c000
        plp
@done:  rts
half:   ldy #0
@cell:  lda line,x
        cmp (ptr1),y
        beq :+
        sta (ptr1),y
:       inx
        inx
        iny
        cpy #40
        bne @cell
        rts
rows:
.repeat 24,I
        .word $400+(I .mod 8)*128+(I/8)*40
.endrepeat
