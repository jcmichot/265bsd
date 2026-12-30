; X80. Preserve MOS pseudo-registers and keep interrupt state unchanged.
.setcpu "65C02"
.segment "CODE"
    jmp enter
    .byte 0,0,0
enter:
    ldx #31
:   lda $40,x
    sta $9e20,x
    dex
    bpl :-
    lda api+14
    sta $9e0a
    lda api+15
    sta $9e0b
    stz $40
    lda #$b8
    sta $41
    jsr $8100
    pha
    ldx #31
:   lda $9e20,x
    sta $40,x
    dex
    bpl :-
    pla
    pha
    asl
    tay
    lda messages,y
    ldx messages+1,y
    jsr print
    pla
    ldx #0
    rts
messages: .word ok,absent,arp,udp,args
ok: .byte "CSUDP OK",10,0
absent: .byte "CS8900A ABSENT",10,0
arp: .byte "ARP TIMEOUT",10,0
udp: .byte "UDP TIMEOUT",10,0
args: .byte "MESSAGE TOO LONG",10,0
