; Adapter les opérandes absolus des huit accès à la carte.
; Un accès indexé peut lire le port DATA deux fois et avancer son pointeur.
.setcpu "65C02"
.segment "CODE"
.export _bindslot
_bindslot:
        asl
        asl
        asl
        asl
        ora #$84
        sta _mode+1
        sta _setmode+1
        inc
        sta _high+1
        sta _sethigh+1
        inc
        sta _low+1
        sta _setlow+1
        inc
        sta _dataread+1
        sta _datawrite+1
        rts

.macro port reader,writer
.export reader,writer
reader: lda $c000
        ldx #0
        rts
writer: sta $c000
        rts
.endmacro
port _mode,_setmode
port _high,_sethigh
port _low,_setlow
port _dataread,_datawrite
