; RAMWorks V7. Bank 0 of the reserved area contains pinned metadata.
; Blocks 0/1 start at $1e00/$2000. All inode sectors fit below $a200.
; This module executes with RAMRD and RAMWRT enabled. The Language Card
; and ZP stay in MAIN. Transfer data through the resident LC copy loop.
.setcpu "65C02"
.macpack longbranch
.org $0800
home=$74
source=$70
target=$72
ptr=$88
frame=$0910
left=frame
buffer=frame+2
offset=frame+4
ino=frame+8
write=frame+10
done=frame+11
saved=$0980
command=$0900
block=$0901
unit=$0903
page=$0904
idx=$0905
dirty=$0906
tag=$0907
count=$0909
allocated=$090a
slot=$090b
answer=$090d
banks=$0a00
maxblock=$0a20
maxino=$0a22
rootCopy=$1c00
upper=$1800
upperTag=$0920
relative=$0922
group=$0924
isLeaf=$0925
borrowed=$0926
leaf=$1a00
super=$2000
hot=$f8ee
kernelSB=$f6e3
; Temporary ZP trampoline. The driver restores the entire region on exit.
helper:
 stz $c004
 stz $c002
 sta $c073
 jsr $d040
 lda home
 sta $c073
 stz $c003
 stz $c005
 rts
getDMA:
 stz $c002
 ldx $12bd ; V7 io() immediate, relocated for X80-20
 bra restoreRD
getFrame:
 stz $c002
 lda $6646,y
restoreRD:
 stz $c003
 rts
helperEnd:
.assert helperEnd-helper<=$2a,error,"trampoline size"
.res $0897-*,0
exit:
 stz $c002
; $089a in MAIN restores P and bank zero.
.res $0b00-*,0
; Return the physical bank and page for the requested V7 sector.
translate:
 lda block
 cmp maxblock
 lda block+1
 sbc maxblock+1
 bcs invalid
 clc
 lda block
 adc #14
 sta page
 lda block+1
 adc #0
 sta unit
 ldy #0
: lda unit
 bne subtract
 lda page
 cmp #94
 bcc found
subtract:
 sec
 lda page
 sbc #94
 sta page
 bcs :+
 dec unit
: iny
 bra :--
found:
 asl
 inc
 inc
 sta page
 lda banks,y
 sta unit
 clc
 rts
invalid:
 sec
 rts
; AX is the MAIN pointer. Y selects read (0) or write (2).
sector:
 pha
 tya
 eor #2
 stx $75
 tax
 pla
 sta source,x
 lda $75
 sta source+1,x
 tya
 tax
 stz source,x
 lda page
 sta source+1,x
 tya
 clc
 adc #3
 tax
 lda unit
 jmp $46
; Read a V7 single indirect sector into the write-through cache.
; ZP cannot read two physical AUX banks simultaneously. The DMA sector
; therefore stages metadata only. Payload never passes through DMA.
loadLeaf:
single:
 lda hot+43
 sta block
 lda hot+44
 sta block+1
leafReady:
 ora block
 beq invalid
 lda block
 cmp tag
 bne load
 lda block+1
 cmp tag+1
 beq good
load:
 jsr translate
 bcs invalid
 lda #0
 jsr $46+getDMA-helper
 ldy #0
 jsr sector
 lda home
 sta unit
 lda #>leaf
 sta page
 lda #0
 jsr $46+getDMA-helper
 ldy #2
 jsr sector
 lda block
 sta tag
 lda block+1
 sta tag+1
good:
 clc
 rts
flush:
 lda dirty
 beq :+
 lda home
 sta unit
 lda #>leaf
 sta page
 lda #0
 jsr $46+getDMA-helper
 ldy #0
 jsr sector
 lda tag
 sta block
 lda tag+1
 sta block+1
 jsr translate
 lda #0
 jsr $46+getDMA-helper
 ldy #2
 jsr sector
: rts
; The pinned inode table is the authoritative cache. All metadata
; writes, including chmod, truncate and unlink, reach those same pages.
getInode:
 sec
 lda ino
 sbc #1
 sta ptr
 lda ino+1
 sbc #0
 sta ptr+1
 lda ptr
 cmp maxino
 lda ptr+1
 sbc maxino+1
 jcs finish
 lda ptr
 lsr ptr+1
 ror
 lsr ptr+1
 ror
 clc
 adc #$22
 sta ptr+1
 lda ptr
 ror
 ror
 ror
 and #$c0
 sta ptr
 ldy #63
: lda (ptr),y
 sta hot,y
 dey
 bpl :-
 lda #1
 sta answer
 stz $c004
 lda #127
 sta $6639
 jmp finish
; All ordinary V7 operations, including directories, use this device.
device:
 lda saved
 sta block
 lda saved+1
 sta block+1
 jsr translate
 bcs badIO
 ldy #0
 lda $42
 cmp #1
 beq io
 cmp #2
 bne badIO
 ldy #2
 lda block
 cmp upperTag
 bne checkLeaf
 lda block+1
 cmp upperTag+1
 bne checkLeaf
 stz upperTag
 stz upperTag+1
checkLeaf:
 lda block
 cmp tag
 bne io
 lda block+1
 cmp tag+1
 bne io
 stz tag
 stz tag+1
io:
 lda $44
 ldx $45
 jsr sector
 jmp finish
badIO:
 lda #$27
 sta answer
 jmp finish
; Only V7 beginWrite and finishWrite call this path. The current root
; image includes any pending changes. Preserve all 512 bytes, not just
; allocation counters. A read-only failure can call finish without begin.
switchVolume:
 ; Read the secondary selector by temporarily retargeting the ZP helper.
 lda #<$6639
 sta $46+getFrame-helper+4
 ldy #0
 jsr $46+getFrame-helper
 cmp #0
 beq restoreRoot
 inc borrowed
 ldx #0
: .repeat 2,I
 lda kernelSB+256*I,x
 sta rootCopy+256*I,x
 lda super+256*I,x
 sta kernelSB+256*I,x
 .endrepeat
 inx
 bne :-
 bra switched
restoreRoot:
 lda borrowed
 beq switched
 stz borrowed
 ldx #0
: .repeat 2,I
 lda rootCopy+256*I,x
 sta kernelSB+256*I,x
 .endrepeat
 inx
 bne :-
switched:
 inc answer
 jmp finish
.res $1014-*,0
dispatch:
 stz $c005
 sta command
 stz answer
 ldx #$2f
: lda $46,x
 sta saved,x
 dex
 bpl :-
 ldx #helperEnd-helper-1
: lda helper,x
 sta $46,x
 dex
 bpl :-
 lda banks
 sta home
 lda command
 cmp #1
 jeq switchVolume
 cmp #3
 jeq device
 ldy #12
: jsr $46+getFrame-helper
 sta frame,y
 
 dey
 bpl :-
 lda command
 jeq getInode
 jsr transfer
 stz $c004
 ldx #12
: lda frame,x
 sta $6646,x
 dex
 bpl :-
finish:
 ldx #$2f
: lda saved,x
 sta $46,x
 dex
 bpl :-
 lda answer
 ldx #0
 stz $c004
 jmp exit
; V7 already checked access, bounds and EOF. Handle only regular files
; and complete sectors. Leave partial sectors, tree growth and free-list
; refill work to the original mapper. Update offsets as one transaction.
transfer:
 lda hot+1
 and #$f0
 cmp #$80
 jne out
 lda offset
 jne out
 lda offset+1
 and #1
 jne out
 lda offset+3
 jne out
 lda offset+2
 cmp #17
 jcs out
 lda left+1
 cmp #2
 jcc out
 ; Keep the 16-bit logical sector until the V7 level is known.
 lda offset+2
 lsr
 sta relative+1
 lda offset+1
 ror
 sta idx
 stz dirty
 stz allocated
 stz isLeaf
 lda kernelSB+6
 sta count
 lda relative+1
 bne double
 lda idx
 cmp #138
 bcs double
 cmp #10
 bcc next
 bra simple
double:
 sec
 lda idx
 sbc #138
 sta relative
 lda relative+1
 sbc #0
 asl relative
 rol
 sta group
 lsr relative
 lda relative
 sta idx
 jsr resolveDouble
 jcs commit
 bra fromLeaf
simple:
 sec
 sbc #10
 sta idx
 jsr loadLeaf
 jcs commit
fromLeaf:
 inc isLeaf
next:
 lda left+1
 cmp #2
 jcc commit
 lda isLeaf
 bne indirect
 lda idx
 cmp #10
 bcs simple
 sta ptr
 asl
 adc ptr
 clc
 adc #<(hot+13)
 sta ptr
 lda #>(hot+13)
 adc #0
 sta ptr+1
 bra slotReady
out:
 rts
indirect:
 lda idx
 cmp #128
 jcs commit
 asl
 asl
 sta ptr
 lda #>leaf
 adc #0
 sta ptr+1
 inc ptr
 inc ptr
slotReady:
 lda (ptr)
 sta block
 ldy #1
 lda (ptr),y
 sta block+1
 ora block
 bne mapped
 lda write
 jeq commit
 ; Batch the current V7 free-list group. A count of one indicates a
 ; chained list record which must be processed by the standard mapper.
 lda count
 cmp #2
 bcc commit
 cmp #51
 bcs commit
 dec count
 lda count
 asl
 asl
 tax
 lda kernelSB+10,x
 sta block
 lda kernelSB+11,x
 sta block+1
 jsr translate
 bcs undo
 lda block
 sta (ptr)
 ldy #1
 lda block+1
 sta (ptr),y
 inc allocated
 lda isLeaf
 beq copy
 inc dirty
 bra copy
undo:
 inc count
 bra commit
mapped:
 jsr translate
 bcs commit
copy:
 ldy #0
 lda write
 beq :+
 ldy #2
: lda buffer
 ldx buffer+1
 jsr sector
 ; The native transfer routine advances both the pointer and total.
 inc idx
 inc buffer+1
 inc buffer+1
 inc done+1
 inc done+1
 inc offset+1
 inc offset+1
 bne :+
 inc offset+2
: dec left+1
 dec left+1
 jmp next
commit:
 jsr flush
 lda allocated
 beq :+
 lda count
 sta kernelSB+6
 sta super+6
 sec
 lda kernelSB+420
 sbc allocated
 sta kernelSB+420
 sta super+420
 lda kernelSB+421
 sbc #0
 sta kernelSB+421
 sta super+421
: rts
; Double indirect V7 tree. The top sector is read-only here. Let the
; ordinary mapper create missing branches and invalidate both cache tags.
resolveDouble:
 lda hot+46
 sta block
 lda hot+47
 sta block+1
 ora block
 beq missing
 lda block
 cmp upperTag
 bne reload
 lda block+1
 cmp upperTag+1
 beq lookup
reload:
 jsr translate
 bcs missing
 lda #0
 jsr $46+getDMA-helper
 ldy #0
 jsr sector
 lda home
 sta unit
 lda #>upper
 sta page
 lda #0
 jsr $46+getDMA-helper
 ldy #2
 jsr sector
 lda block
 sta upperTag
 lda block+1
 sta upperTag+1
lookup:
 lda group
 asl
 asl
 tax
 lda upper+2,x
 sta block
 lda upper+3,x
 sta block+1
 jmp leafReady
missing:
 sec
 rts
.res $1800-*,0
