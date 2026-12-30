; Extended cache only. The first 1024 disk blocks use sixteen
; dedicated slots rather than eight. Mapped data and indirect leaves
; remain in 32..63 or 96..127, including direct invalidation.
.setcpu "65C02"
.org $4b68
        cpy #4
        bcs stream
        and #15
        ora #64
        rts
stream: and #127
        ora #32
        rts
