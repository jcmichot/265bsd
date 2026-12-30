; Native 16-bit heap. Each live block starts with (next, size).
; Keep the on-process format identical to memory.c. No heap state
; persists in the shared zero-page scratch after this system call.
.segment "HEAP"
heapEntry:
.scope heap
op      = $9f04
arg     = $9f10
second  = $9f12
result  = $9f1a
brkptr  = $9df0
head    = $9df2
base    = $9df4
floor   = $9df6
link    = $60
node    = $62
at      = $64
need    = $66
limit   = $68
old     = $6a
src     = $6c
dst     = $6e
count   = $70

.macro copy16 from,to
        lda from
        sta to
        lda from+1
        sta to+1
.endmacro
.macro compare left,right
        lda left
        cmp right
        lda left+1
        sbc right+1
.endmacro
.macro loadptr ptr,to
        lda (ptr)
        sta to
        ldy #1
        lda (ptr),y
        sta to+1
.endmacro
.macro saveptr from,ptr
        lda from
        sta (ptr)
        ldy #1
        lda from+1
        sta (ptr),y
.endmacro
        ; First use: Process.bytes is at offset 35 in a 39-byte record.
        bne dispatch
        lda #<(_tasks+35)
        sta node
        lda #>(_tasks+35)
        sta node+1
        txa
        beq init
advance:
        clc
        lda node
        adc #39
        sta node
        bcc :+
        inc node+1
:       dex
        bne advance
init:   lda (node)
        sta base
        sta floor
        sta brkptr
        ldy #1
        lda (node),y
        ora #$80
        sta base+1
        sta floor+1
        sta brkptr+1
dispatch:
        inc $e0fc
        bne :+
        inc $e0fd
:
        stz $9dfc
        stz $9dfd
        lda $9def
        cmp #$9d
        beq :+
        cmp #$9b
        beq :+
        jmp broken
:       jsr checkContext
        lda op
        cmp #4
        bcc :+
        jmp changeBreak
:       cmp #2
        beq product
        bcc ordinary
        lda second+1
        cmp #$1d                ; impossible even with an empty process image
        bcs noMemory
        copy16 second,need
        bra resize
ordinary:
        cmp #1
        bne allocate
        stz need
        stz need+1
resize: lda arg+1
        bne existing
        lda arg
        beq checkSize
        bra existing
existing:
        jsr adjustPointer
        bra prepare
allocate:
        copy16 arg,need
checkSize:
        lda need
        ora need+1
        beq done
prepare:
        jsr includeGuards
        bra restart
noMemory:
        lda #12
        sta $9dfc
done:   lda #0
        tax
        rts

; Checked shift-and-add multiplication for calloc.
product:
        ; Arguments are private scratch until the syscall returns.
        stz need
        stz need+1
mul:    lsr second+1
        ror second
        bcc shift
        clc
        lda need
        adc arg
        sta need
        lda need+1
        adc arg+1
        bcs noMemory
        sta need+1
shift:  lda second
        ora second+1
        beq checkSize
        asl arg
        rol arg+1
        bcs noMemory
        bra mul

; Search in address order. link holds the address of the previous
; next field, so removing a node merges both adjacent holes.
restart:
        lda #<head
        sta link
        lda #>head
        sta link+1
        copy16 floor,at
scan:   loadptr link,node
        lda node+1
        bne live
        lda old+1
        beq :+
        jmp badPointer
:       stz limit
        lda $9def
        sta limit+1
        bra fit
live:   jsr verify
        lda old+1
        beq gap
        clc
        lda node
        adc #4
        tax
        lda node+1
        adc #0
        cmp old+1
        bne next
        cpx arg
        bne next
        jmp found
gap:    copy16 node,limit
fit:    lda at
        and #1
        clc
        adc at
        sta at
        bcc :+
        inc at+1
:       clc
        lda at
        adc #4
        sta dst
        lda at+1
        adc #0
        sta dst+1
        jsr fits
        bcs insert
        lda node+1
        bne :+
        jmp noMemory
:
next:   jsr endOfBlock
        copy16 node,link
        bra scan
insert: saveptr node,at
        saveptr at,link
        copy16 at,node
        copy16 dst,result
        jsr stamp
        lda op
        cmp #2
        bne returnOk
zero:   lda #0
        sta (dst)
        inc dst
        bne :+
        inc dst+1
:       lda dst
        cmp limit
        bne :+
        lda dst+1
        cmp limit+1
        beq returnOk
:       bra zero
returnOk:
        jmp done

found:  lda need
        ora need+1
        bne grow
        jsr poison
        loadptr node,src
        saveptr src,link
        lda src+1
        bne returnOk
        copy16 at,brkptr
        bra returnOk
grow:   compare node,floor
        bcc fallback
        loadptr node,limit
        lda limit+1
        bne :+
        lda $9def
        sta limit+1
:       copy16 arg,dst
        jsr fits
        bcc fallback
        copy16 dst,result
        jsr stamp
        bra returnOk
fallback:
        copy16 need,second
        jmp overlayCall

; Calculate payload end. Reject wraparound before comparing addresses.
fits:   clc
        lda dst
        adc need
        tax
        lda dst+1
        adc need+1
        bcs overflow
        tay
        cpx limit
        sbc limit+1
        bcc yes
        cpy limit+1
        bne overflow
        cpx limit
        bne overflow
yes:    stx limit
        sty limit+1
        sec
        rts
overflow:
        clc
        rts
.segment "RTCIO"
setSize:
        ldy #2
        lda need
        sta (node),y
        iny
        lda need+1
        sta (node),y
        dey
        dey
        lda (node),y
        bne :+
        copy16 limit,brkptr
:       rts

.segment "HEAP"
; Advance the free-space cursor without crossing a raw sbrk reservation.
endOfBlock:
        ldy #2
        clc
        lda (node),y
        adc node
        sta src
        iny
        lda (node),y
        adc node+1
        sta src+1
        clc
        lda src
        adc #4
        sta src
        bcc :+
        inc src+1
:       compare src,at
        bcc :+
        copy16 src,at
:       rts

.segment "GUARD"
changeBreak:
        copy16 base,at
        copy16 head,node
walk:   lda node+1
        beq goal
        jsr verify
        jsr endOfBlock
        lda (node)
        tax
        ldy #1
        lda (node),y
        sta node+1
        stx node
        bra walk
goal:
        lda op
        cmp #5
        bne bounds
        clc
        lda arg
        adc brkptr
        sta arg
        lda arg+1
        adc brkptr+1
        sta arg+1
bounds: compare arg,at
        bcc bad
        lda arg
        cmp #1
        lda arg+1
        sbc $9def
        bcs bad
        lda op
        cmp #5
        bne :+
        copy16 brkptr,result
:       lda arg
        cmp brkptr
        bne update
        lda arg+1
        cmp brkptr+1
        beq finish
update: ldx #1
:       lda arg,x
        sta brkptr,x
        sta floor,x
        dex
        bpl :-
finish: jmp done
bad:    lda #12
        sta $9dfc
        lda #$ff
        sta result
        sta result+1
        bra finish
; Each header is followed by two guard bytes, the exact user payload
; and two trailer bytes. A corrupt link must never direct a store.
.segment "GUARD"
checkContext:
        lda base+1
        cmp #$80
        bcc broken
        compare floor,base
        bcc broken
        compare brkptr,floor
        bcc broken
        lda brkptr
        cmp #1
        lda brkptr+1
        sbc $9def
        bcs broken
        lda head+1
        bne :+
        lda head
        bne broken
:       rts

.segment "GUARD"
broken:
corrupt:
        lda #6
        sta $e0f3
        inc $e0f4
        jmp reject
adjustPointer:
        sec
        lda arg
        sbc #2
        sta arg
        lda arg+1
        sbc #0
        sta arg+1
        sta old+1
        cmp #$80
        bcs :+
        jmp badPointer
:
        rts

.segment "HEAP"
includeGuards:
        lda need
        ora need+1
        beq :+
        clc
        lda need
        adc #4
        sta need
        lda need+1
        adc #0
        sta need+1
        bcs refuse
        cmp #$1d
        bcs refuse
:       rts

badPointer:
        lda #2
        sta $e0f3
        lda arg
        cmp $9df8
        bne :+
        lda arg+1
        cmp $9df9
        bne :+
        inc $e0f3
        inc $e0f6              ; same address as the most recent free
:
        inc $e0f5
        bra reject
refuse:
        lda #12
        sta $9dfc
reject:
        lda op
        cmp #4
        bcc :+
        lda #$ff
        sta result
        sta result+1
:
        ldx heapSP
        txs
        jmp done

.segment "GUARD"
verify:
        compare node,base
        bcc broken
        lda node
        cmp #$f8
        lda node+1
        sbc #$9c
        bcs broken
        ldy #2
        lda (node),y
        sta count
        iny
        lda (node),y
        sta count+1
        cmp #$1d
        bcs damaged
        bne :+
        lda count
        cmp #5
        bcc damaged
:       clc
        lda node
        adc count
        sta src
        lda node+1
        adc count+1
        sta src+1
        clc
        lda src
        adc #4
        sta src
        bcc :+
        inc src+1
:       compare brkptr,src
        bcc damaged
        loadptr node,count
        lda count+1
        ora count
        beq :+
        compare count,src
        bcc damaged
        lda count
        cmp #$f8
        lda count+1
        sbc #$9c
        bcs damaged
:       ldy #4
        lda (node),y
        cmp #$a5
        bne damaged
        iny
        lda (node),y
        cmp #$5a
        bne damaged
        jsr trailer
        lda (src)
        cmp #$5a
        bne damaged
        ldy #1
        lda (src),y
        cmp #$a5
        bne damaged
        rts
damaged:jmp corrupt

trailer:
        sec
        lda src
        sbc #2
        sta src
        bcs :+
        dec src+1
:       rts

stamp:
        jsr setSize
        stz $9df9
        copy16 limit,src
        jsr trailer
        lda #$a5
        ldy #4
        sta (node),y
        ldy #1
        sta (src),y
        lda #$5a
        sta (src)
        ldy #5
        sta (node),y
        clc
        lda result
        adc #2
        sta result
        bcc :+
        inc result+1
:       copy16 result,dst
        copy16 src,limit
        rts

; verify left src pointing just beyond the payload. For a one-byte
; allocation the two ends coincide. Never sweep the interior.
poison:
        copy16 arg,$9df8
        lda src
        bne :+
        dec src+1
:       dec src
        lda #$dd
        ldy #6
        sta (node),y
        sta (src)
        rts
.endscope
