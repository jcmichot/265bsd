; BRK 91/12 returns up to eight raw V7 records at DATA. Reuse 91/2's
; path, type, alignment and EOF checks, including access via the VFS.
.setcpu "65C02"
.org $b7d0
        cmp #12
        beq batch
        jmp $b3a2
batch:  jmp $aff6
.assert * = $b7da, error, "dispatch"
buffer: lda $9f04
        cmp #12
        beq many
        lda #$84
        jsr $600e
        ldx #0
        lda #16
        jsr $b085
        jmp $b09a
many:   lda #$80
        jsr $600e
        ldx #0
        lda #128
        jsr $b085
        jmp $b44b
.assert * <= $b800, error, "POSIX end"
