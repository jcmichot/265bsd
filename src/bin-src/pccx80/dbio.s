; Native X80 version of the account reader. X80 has no BRK descriptors.
; Keep a cursor and a 128-byte window per database and call the current
; VFS through Xapi. All references use relocatable absolute words.
.setcpu "65C02"
.export _dbreset, _dbbyte
.import _x80api
ptr = $28
sp = $80

_dbreset:
        tax
        stz avail,x
        stz start,x
        stz high,x
        lda #0
        tax
        rts

_dbbyte:
        sta which
        tax
        lda avail,x
        bne take
        jsr refill
        ldx which
        cmp #0
        beq eof
        cmp #129
        bcs eof
        sta avail,x
        clc
        adc start,x
        sta start,x
        bcc :+
        inc high,x
        beq eof
:       txa
        ror
        ror
        and #$80
        sta cursor,x
take:   dec avail,x
        ldy cursor,x
        inc cursor,x
        lda buffers,y
        ldx #0
        rts
eof:    lda #$ff
        tax
        rts

; VFS find(path) and read(inode, offset32, buffer, length).
refill: lda _x80api
        sta ptr
        lda _x80api+1
        sta ptr+1
        jsr indirect
        jsr indirect
        ldy #12
        lda (ptr),y
        sta readfn
        iny
        lda (ptr),y
        sta readfn+1
        ldy #2
        lda (ptr),y
        sta findfn
        iny
        lda (ptr),y
        sta findfn+1
        lda which
        asl
        tay
        lda paths+1,y
        tax
        lda paths,y
        jsr find
        sta ino
        stx ino+1
        ora ino+1
        beq missing
        sec
        lda sp
        sbc #8
        sta sp
        bcs :+
        dec sp+1
:       lda which
        asl
        tay
        lda windows,y
        sta (sp)
        lda windows+1,y
        ldy #1
        sta (sp),y
        ldx which
        iny
        lda start,x
        sta (sp),y
        iny
        lda high,x
        sta (sp),y
        iny
        lda #0
        sta (sp),y
        iny
        sta (sp),y
        iny
        lda ino
        sta (sp),y
        iny
        lda ino+1
        sta (sp),y
        lda #128
        ldx #0
        jmp (readfn)
missing:rts
find:   jmp (findfn)
indirect:
        ldy #1
        lda (ptr),y
        tax
        lda (ptr)
        sta ptr
        stx ptr+1
        rts

findfn: .word 0
readfn: .word 0
ino:    .word 0
which:  .byte 0
avail:  .word 0
cursor: .word 0
start:  .word 0
high:   .word 0
paths:  .word passwd,group
windows:.word buffers,buffers+128
passwd: .asciiz "/etc/passwd"
group:  .asciiz "/etc/group"
buffers:.res 256,0
