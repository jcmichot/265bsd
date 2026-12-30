; Native PCC foreground overlay loader. Link as raw CODE at $8003,
; immediately after the normal X80 entry jump. ldwin fills the header.
.setcpu "65C02"
.segment "CODE"
base:   jmp load
count:  .byte 0                  ; +3  number of pages, indices start at zero
window: .word 0                  ; +4  target in the $8000..$bfff image
stride: .word 0                  ; +6  padded page length, multiple of 128
path:   .res 48,0                ; +8  absolute path, NUL-terminated
apiVar: .word 0                  ; +56 address of _x80api in crtx80.o
.assert apiVar - base = 56, error, "ldwin header mismatch"
.assert base = $8003, lderror, "link X80 overlay loader at $8003"

; PCC scratch. cc65's software stack is shared with the foreground kernel.
ptr     = $28
off     = $2a
factor  = $2e
index   = $31
sp      = $80

load:   cpx #0
        bne bad
        cmp count
        bcs bad
        sta index
        lda stride
        and #$7f
        bne bad
        lda stride
        ora stride+1
        beq bad
        lda window
        cmp #<end
        lda window+1
        sbc #>end
        bcc bad
        ; The last byte must be at most $bfff. Checking the exclusive
        ; limit separately also rejects 16-bit address wraparound.
        clc
        lda window
        adc stride
        tax
        lda window+1
        adc stride+1
        bcs bad
        cmp #$c0
        bcc valid
        bne bad
        cpx #0
        bne bad
valid:  lda path
        cmp #'/'
        bne bad
        lda path+47
        bne bad
        lda apiVar+1
        cmp #$80
        bcs bound
bad:    lda #$ff
        tax
        rts
bound:  cmp window+1
        bcc ready
        bne bad
        lda apiVar
        cmp window
        bcs bad
ready:

        ; *apiVar -> Xapi, Xapi.volume -> &fs, *volume -> Filesystem.
        lda apiVar
        ldx apiVar+1
        jsr follow
        jsr follow
        jsr follow
        ldy #12                 ; Filesystem.read
        lda (ptr),y
        sta reader
        iny
        lda (ptr),y
        sta reader+1
        ldy #2                  ; Filesystem.find
        lda (ptr),y
        sta finder
        iny
        lda (ptr),y
        sta finder+1
        lda #<path
        ldx #>path
        jsr find
        sta inode
        stx inode+1
        ora inode+1
        beq bad

; Wide offset = index * stride. The 8 by 16 bit product needs three
; bytes even though each individual image fits into the 16 KiB window.
found:  lda stride
        sta factor
        lda stride+1
        sta factor+1
        stz factor+2
        stz off
        stz off+1
        stz off+2
again:  lsr index
        bcc shift
        clc
        .repeat 3,i
        lda off+i
        adc factor+i
        sta off+i
        .endrepeat
shift:  asl factor
        rol factor+1
        rol factor+2
        lda index
        bne again

        ; cc65 read(ino,offset,dst,bytes), last argument in AX.
        ; The kernel pops the other eight bytes on return.
        sec
        lda sp
        sbc #8
        sta sp
        bcs :+
        dec sp+1
:       lda window
        sta (sp)
        ldy #1
        lda window+1
        sta (sp),y
        .repeat 3,i
        iny
        lda off+i
        sta (sp),y
        .endrepeat
        iny
        lda #0
        sta (sp),y
        iny
        lda inode
        sta (sp),y
        iny
        lda inode+1
        sta (sp),y
        lda stride
        ldx stride+1
        jsr read
        cmp stride
        bne failed
        cpx stride+1
        bne failed
        lda #0
        tax
        rts
failed: jmp bad

follow: sta ptr
        stx ptr+1
        ldy #1
        lda (ptr),y
        tax
        lda (ptr)
        sta ptr
        stx ptr+1
        rts
find:   jmp (finder)
read:   jmp (reader)
finder: .word 0
reader: .word 0
inode:  .word 0
end:
