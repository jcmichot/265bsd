; Overlay only immutable code. The loader, VFS vectors and result stay
; in the resident prefix. Preserve both stacks if restoring the caller fails.
.setcpu "65C02"
.segment "STARTUP"
.ifdef ENGINE
.import _runRE
        jmp _runRE
.else
.ifdef AWK
pages = $0e
.else
pages = $16
.endif
.import _entry
.importzp sp,ptr1,ptr2
.export _rx
        bra start
savedSP:.word 0
savedS: .byte 0,0
start:  sta ptr1
        stx ptr1+1
        pha
        phx
        tsx
        stx savedS
        lda sp
        sta savedSP
        lda sp+1
        sta savedSP+1
        ; Xapi.volume is a pointer to a Filesystem pointer.
        ldy #$4e                 ; Xapi.aux
        lda (ptr1),y
        sta aux+1
        iny
        lda (ptr1),y
        sta aux+2
        ldy #$36                 ; *Xapi.banks
        jsr getptr
        lda (ptr2)
.ifdef AWK
        cmp #4                   ; two 4 KiB frames
.else
        cmp #5                   ; three 4 KiB frames
.endif
        bcc disk
        ldy #$56                 ; Xapi.monitor->bankmap
        jsr getptr
        ldy #13
        lda (ptr2),y
        clc
        adc #2
        sta map+1
        iny
        lda (ptr2),y
        adc #0
        sta map+2
        inc available
disk:   jsr deref
        jsr deref
        ldy #2
        lda (ptr1),y
        sta lookup+1
        iny
        lda (ptr1),y
        sta lookup+2
        ldy #12
        lda (ptr1),y
        sta read+1
        iny
        lda (ptr1),y
        sta read+2
        plx
        pla
        jmp _entry
getptr: lda (ptr1),y
        sta ptr2
        iny
        lda (ptr1),y
        sta ptr2+1
        rts
deref:  lda (ptr1)
        ldy #1
        pha
        lda (ptr1),y
        sta ptr1+1
        pla
        sta ptr1
        rts
; Each new exec starts with empty frames. Capture the caller before
; overwriting it, and save the engine before it mutates its own BSS.
_rx:    lda available
        beq cold
        cmp #2
        beq warm
        lda #2
        ldx #pages/2
        jsr copy
cold:   lda #<own
        ldx #>own
        jsr lookup
        sta ino
        stx ino+1
        ora ino+1
        beq error
        lda #<library
        ldx #>library
        jsr lookup
        ldy #0
        jsr load
        bne bad
        lda available
        beq run
        inc available
        lda #2
        jsr engine
        bra run
warm:   lda #1
        jsr engine
run:    jsr $8200
        bra restore
bad:    lda #2
restore:pha
        lda available
        beq reread
        lda #1
        ldx #pages/2
        jsr copy
        bra done
reread: lda ino
        ldx ino+1
        ldy #1
        jsr load
        bne abort
done:   pla
        ldx #0
        rts
abort:  ldx savedS
        txs
        plx
        pla
        lda savedSP
        sta sp
        lda savedSP+1
        sta sp+1
error:  lda #2
        ldx #0
        rts
lookup: jmp $ffff
read:   jmp $ffff
; cc65 fastcall read(ino, self ? 16+512 : 0, $8200, pages*256).
; Do not call runtime helpers in the range being replaced.
load:   pha
        tya
        pha
        sec
        lda sp
        sbc #8
        sta sp
        bcs :+
        dec sp+1
:       ldy #7
        txa
        sta (sp),y
        dey
        pla
        tax
        pla
        sta (sp),y
        lda #0
        dey
        sta (sp),y
        dey
        sta (sp),y
        dey
        txa
        asl
        sta (sp),y
        dey
        asl
        asl
        asl
        sta (sp),y
        dey
        lda #$82
        sta (sp),y
        lda #0
        sta (sp)
        ldx #pages
        jsr read
        cmp #0
        bne :+
        cpx #pages
:       rts
ino:    .word 0
.ifdef AWK
own:    .asciiz "/bin/awk"
library:.asciiz "/lib/ere"
.else
.ifdef ED
own:    .asciiz "/bin/ed"
.else
own:    .asciiz "/bin/vi0"
.endif
library:.asciiz "/lib/bre"
.endif
available: .byte 0
op:     .byte 0
frame:  .byte 0
dest:   .byte 0
; Map sequential 512-byte chunks into the foreground-only MB1 windows
; at $1000-$1fff of logical banks 2,3,4. The kernel selects physical AUX.
engine: ldx #0
copy:   sta op
        stx frame
        lda #$82
        sta dest
loop:   sec
        lda sp
        sbc #3
        sta sp
        bcs :+
        dec sp+1
:       lda frame
        and #7
        asl
        ora #$10
        sta (sp)
        lda frame
        lsr
        lsr
        lsr
        tax
        ldy #1
map:    lda $ffff,x
        sta (sp),y
        iny
        lda op
        sta (sp),y
        lda #0
        ldx dest
aux:    jsr $ffff
        inc frame
        inc dest
        inc dest
        lda dest
        cmp #$82+pages
        bne loop
        rts
        .assert *-start+6 <= $1f6,error,"mailbox overlap"
        .res $200-(*-start+6),0
.endif
