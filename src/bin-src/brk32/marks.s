; Non-destructive cycle marker recognized by the external test harness.
.setcpu "65C02"
.export _mark
_mark: bit $9f07
       rts
