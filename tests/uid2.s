; Run from a private test disk as demo. The set-ID executable belongs
; to uid 0 and gid 33. Fork must preserve real and effective IDs.
.setcpu "65C02"
.segment "CODE"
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
        call 2
        cmp #0
        beq child
        sta $9f04
        call 7
        jmp $0306
child:  call 24
        check 100
        lda $9f80
        check 0
        call 47
        check 20
        lda $9f80
        check 33
        lda #20
        sta $9f04
        stz $9f05
        call 46
        check 0
        lda #100
        sta $9f04
        stz $9f05
        call 23
        check 0
        stz $9f04
        stz $9f05
        call 23
        check 255
        call 24
        check 100
        lda $9f80
        check 100
        call 47
        lda $9f80
        check 20
        ldx #0
loop:   lda message,x
        beq fail
        phx
        jsr $0300
        plx
        inx
        bra loop
fail:   jmp $0306
message: .asciiz "CREDS-OK"
