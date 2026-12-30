; READLINE submits the line before the legacy MP1 parser sees it.
; Keep ordinary submissions free of disk accesses.
.setcpu "65C02"
line=$edc0
running=$5040
occupied=$503f
current=$5041
choice=$197e
request=$197f
tick=$197d
fetch=$1912
.org $8c91
idle:   lda running
        beq key
        lda line
        bne key
        bit $c000
        bmi key
        lda #'r'
        jsr dispatch
        jmp $9879
key:    jsr $99b4
        jmp $944b
cmd:    .asciiz "xj"
dispatch:
        sta request
        ldx #2
:       lda cmd,x
        sta line,x
        dex
        bpl :-
        rts
.res $8cc3-*,$ea
.org $97e1
        stz current
        stz choice
        ldx #0
:       lda line,x
        beq end
        inx
        bne :-
end:    dex
        cpx #255
        beq normal
        lda line,x
        cmp #' '
        beq end
        cmp #'&'
        beq load
        lda occupied
        beq normal
        ldx #0
load:   phx
        lda #<16931
        ldx #>16931
        jsr fetch
        bne failed
        plx
        jmp $6900
failed: plx
normal: rts
.res $9833-*,$ea
.org $6900
        cpx #0
        bne amp
        lda line
        cmp #'j'
        bne :+
        ldx #4
loop:   lda line,x
        cmp jobs,x
        bne done
        dex
        bpl loop
        jmp dispatch
:       cmp #'f'
        beq check
        cmp #'b'
        bne done
check:  ldx line+1
        cpx #'g'
        bne done
        jmp parse
done:   rts
jobs:   .asciiz "jobs"
parse:  ldx line+2
        beq direct
        cpx #32
        bne done
        ldx line+3
        cpx #37
        bne :+
        ldx line+4
:       cpx #'1'
        bcc done
        cpx #'5'
        bcs done
        txa
        and #15
        sta choice
        lda line
direct: jmp dispatch
amp:
        ; Only simple commands with an unquoted trailing ampersand.
        stx last
        cpx #1
        bcc leave
        ldy #0
:       lda line,y
        cmp #' '
        bne start
        iny
        bra :-
start:  cmp #'/'
        bne bare
        ldx #0
:       lda line,y
        cmp prefix,x
        bne leave
        iny
        inx
        cpx #5
        bne :-
bare:   sty first
        ldx #0
next:   ldy first
match:  lda allowed,x
        beq boundary
        cmp line,y
        bne skip
        iny
        inx
        bra match
skip:   inx
        lda allowed-1,x
        bne skip
        lda allowed,x
        bne next
leave:  rts
boundary:
        cpy last
        beq accept
        lda line,y
        cmp #' '
        bne skip
scan:   iny
        cpy last
        beq accept
        lda line,y
        cmp #'&'
        beq leave
        cmp #'|'
        beq leave
        cmp #'>'
        beq leave
        cmp #'<'
        beq leave
        cmp #';'
        beq leave
        cmp #92
        beq leave
        cmp #34
        beq leave
        cmp #39
        bne scan
        rts
accept: lda occupied
        cmp #15
        beq leave
        ldx last
:       stz line,x
        dex
        lda line,x
        cmp #' '
        beq :-
        lda $3e7
        dec
        sta tick
        lda #128
        sta current
        rts
first:  .byte 0
last:   .byte 0
prefix: .byte "/bin/"
allowed:.asciiz "cksum"
        .asciiz "dd"
        .byte 0
.res $6b00-*,0
