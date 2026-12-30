; Native ld -X reserves $8000..$8002 for JMP _main.
; Native relocations patch only the two words below. The rest of
; this first object is fixed at $8003 by the link order in pc.mk.
.setcpu "65C02"
.segment "STARTUP"
.export _body, _image_end, _pstore, _pcheck
.import _value, _storeword, _checkword
_body: jmp $ffff
_image_end: .word $ffff

; PCC places argument one in AX and argument two above the return PC.
; Tail-call a cc65 fastcall function without disturbing the caller stack.
.macro bridge name,handler
name:
    pha
    phx
    tsx
    lda $0105,x
    sta _value
    lda $0106,x
    sta _value+1
    plx
    pla
    jmp handler
.endmacro
bridge _pstore,_storeword
bridge _pcheck,_checkword
.ifdef TEXTIO
.export _z13,_z14
.import _putint,_putchr
bridge _z13,_putint
bridge _z14,_putchr
.endif
.ifdef SETLIB
.export _z21
.import _op21
bridge _z21,_op21
.export _z22
.import _op22
bridge _z22,_op22
.export _z23
.import _op23
bridge _z23,_op23
.export _z24
.import _op24
bridge _z24,_op24
.export _z25
.import _op25
bridge _z25,_op25
.export _z26
.import _op26
bridge _z26,_op26
.export _z27
.import _op27
bridge _z27,_op27
.export _z28
.import _op28
bridge _z28,_op28
.export _z29
.import _op29
bridge _z29,_op29
.export _z30
.import _op30
bridge _z30,_op30
.endif
.ifdef MATHLIB
.export _z40
.import _op40
bridge _z40,_op40
.export _z41
.import _op41
bridge _z41,_op41
.export _z42
.import _op42
bridge _z42,_op42
.export _z44
.import _op44
bridge _z44,_op44
.export _z45
.import _op45
bridge _z45,_op45
.export _z46
.import _op46
bridge _z46,_op46
.export _z47
.import _op47
bridge _z47,_op47
.endif
.ifndef NUMERIC
.export _z36,_z37
.import _op36,_op37
bridge _z36,_op36
bridge _z37,_op37
.ifdef TEXTIO
.export _z92,_z94
.import _binput,_rawput
bridge _z92,_binput
bridge _z94,_rawput
.endif
.export _z38
.import _op38
bridge _z38,_op38
.else
.export _get2,_get4,_put2,_put4,_ncopy
.import _loadtwo,_loadfour,_savetwo,_savefour,_copydata
bridge _get2,_loadtwo
bridge _get4,_loadfour
bridge _put2,_savetwo
bridge _put4,_savefour
bridge _ncopy,_copydata
.ifdef NUMFILE
.export _nfget,_nfput
.import _readcomp,_sendcomp
bridge _nfget,_readcomp
bridge _nfput,_sendcomp
.endif
.endif
.ifdef EXTNUM
.export _pn,_dpush,_dvar
.import _allocateptr,_enterframe,_bindvar
bridge _pn,_allocateptr
bridge _dpush,_enterframe
bridge _dvar,_bindvar
.endif
