; Register ABI on entry: read guest memory, write supervisor memory.
; ALTZP still points into the guest. The scratch bytes are outside cc65 ZP.
; Pack argv and envp into the unused supervisor window, with all pointers
; rebased. execArgs checks the 160/512-byte kernel limits before commit.
src=$72
dst=$74
vec=$76
table=$78
marshal:
        lda #0
        sta dst
        lda #$92
        sta dst+1
        lda $9f10
        sta src
        lda $9f11
        sta src+1
        jsr string
        bcs failed
        stz $9f10
        lda #$92
        sta $9f11
        ldx #2
        lda #$90
        jsr vector
        bcs failed
        ldx #4
        lda #$91
        jsr vector
        bcc complete
failed: lda #$ff
        sta op
complete:
        jmp copied
vector: sta table+1
        stz table
        lda $9f10,x
        sta vec
        lda $9f11,x
        sta vec+1
        stz $9f10,x
        lda table+1
        sta $9f11,x
        lda vec
        ora vec+1
        beq endvec
nextarg:
        lda vec+1
        jsr check
        bcs invalid
        lda (vec)
        sta src
        inc vec
        bne :+
        inc vec+1
:       lda vec+1
        jsr check
        bcs invalid
        lda (vec)
        sta src+1
        inc vec
        bne :+
        inc vec+1
:       ora src
        beq endvec
        lda table
        cmp #254
        bcs invalid
        lda dst
        sta (table)
        inc table
        lda dst+1
        sta (table)
        inc table
        jsr string
        bcc nextarg
invalid:sec
        rts
endvec: lda #0
        sta (table)
        inc table
        sta (table)
        clc
        rts
string: lda src+1
        jsr check
        bcs invalid
        lda dst+1
        cmp #$98
        bcs invalid
        lda (src)
        sta (dst)
        inc src
        bne :+
        inc src+1
:       inc dst
        bne :+
        inc dst+1
:       cmp #0
        bne string
        clc
        rts
check:  cmp #2
        bcc invalid
        and #$f0
        cmp #$c0
        beq invalid
        clc
        rts
