; The SNES program in nes_core_tests.cpp (kScope), LoROM at $8000. The whole screen is one colour:
; white while X, L or R of the first pad is held, else where the Super Scope last latched the beam
; (the low byte: H, the high byte: V, 7 bits), black without a latch in the frame.
        sei
        clc
        xce
        sep #$20
        lda #$0f        ; screen on, no layers
        sta $2100
        lda #$80        ; the scope's pin may latch the counters
        sta $4201
        lda #$01        ; read the pads by themselves
        sta $4200
loop:   lda $4212       ; the next vertical blank's start
        bmi loop
wait:   lda $4212
        bpl wait
        ldx #$00        ; about seven lines: the pads are read
delay:  dex
        bne delay
        stz $2121
        lda $4218
        and #$70        ; X, L, R
        beq scope
        lda #$ff
        sta $2122
        sta $2122
        bra loop
scope:  lda $213f
        and #$40
        beq none
        lda $213c
        sta $2122
        lda $213d
        and #$7f
        sta $2122
        bra loop
none:   stz $2122
        stz $2122
        bra loop
