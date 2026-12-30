; Shared by the two Ethernet drivers, including the small VFS readers.
; The image builder checks these resident offsets before installation.
.setcpu "65C02"
.import _host, _nextHop
.export _selectHop
ip = $654c
gateway = ip + 4
mask = ip + 8
.code
_selectHop:
        lda ip
        beq invalid
        ldx #3
        ldy #0
compare:
        lda _host,x
        eor ip,x
        beq same
        iny
        and mask,x
        bne remote
same:   dex
        bpl compare
        cpy #0
        beq invalid
        lda #<_host
        ldx #>_host
        bra save
remote: lda gateway
        beq invalid
        lda #<gateway
        ldx #>gateway
save:   sta _nextHop
        stx _nextHop+1
        lda #1
        ldx #0
        rts
invalid:lda #0
        tax
        rts
