; Native X80 foreground implementation. A/X points to the Xapi table.
.setcpu "65C02"
.org $8000
        sta $70
        stx $71
        ldy #4
        lda ($70),y
        sta print+1
        iny
        lda ($70),y
        sta print+2
        lda #<message
        ldx #>message
print:  jsr $ffff
        lda #0
        tax
        rts
message: .byte "X80 OK",10,0
