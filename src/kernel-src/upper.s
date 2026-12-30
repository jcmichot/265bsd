.setcpu "65C02"
.segment "CODE"
loop:   jsr $0309
        cmp #0
        beq done
        cmp #'a'
        bcc print
        and #$df
print:  jsr $0300
        jsr $0303
        bra loop
done:   jmp $0306
