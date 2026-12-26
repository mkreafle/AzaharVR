; The program in nes_core_tests.cpp (kZapper): ca65, linked at $C000.
; Light gun test: a white 64x64 square on black at x 96..159, y 88..151. $00 light seen,
; $01 trigger; the square goes red when the trigger is held with light seen, blue without.
.segment "HEADER"
.byte "NES",$1A,1,0,0,0
.segment "ZEROPAGE"
light: .res 1
trig: .res 1
.segment "CODE"
reset: sei
 cld
 ldx #$FF
 txs
 lda #0
 sta $2000
 sta $2001
v1: bit $2002
 bpl v1
v2: bit $2002
 bpl v2
 lda #0
 ldx #0
 lda #$3F
 sta $2006
 lda #0
 sta $2006
 lda #$0F
 sta $2007
 lda #$30
 sta $2007
 ; tile 1: solid (CHR RAM)
 lda #0
 sta $2006
 sta $2006
 ldx #16
zz: sta $2007
 dex
 bne zz
 lda #$FF
 ldx #8
o: sta $2007
 dex
 bne o
 lda #0
 ldx #8
o2: sta $2007
 dex
 bne o2
 lda #$20
 sta $2006
 lda #0
 sta $2006
 ldy #4
 ldx #0
c: sta $2007
 inx
 bne c
 dey
 bne c
 ldy #11
row: tya
 lsr
 lsr
 lsr
 ora #$20
 sta $2006
 tya
 asl
 asl
 asl
 asl
 asl
 ora #12
 sta $2006
 lda #1
 ldx #8
t: sta $2007
 dex
 bne t
 iny
 cpy #19
 bne row
main: bit $2002
w: bit $2002
 bpl w
 ldy #$30
 lda trig
 beq d
 ldy #$21
 lda light
 beq d
 ldy #$16
d: lda #$3F
 sta $2006
 lda #1
 sta $2006
 sty $2007
 lda #0
 sta $2006
 sta $2006
 sta $2005
 sta $2005
 sta light
 sta trig
 lda #$08
 sta $2001
 ldx #0
 ldy #12
poll: lda $4017
 and #$10
 beq p1
 sta trig
p1: lda $4017
 and #$08
 bne p2
 lda #1
 sta light
p2: dex
 bne poll
 dey
 bne poll
 bit $2002
 jmp main
nmi: rti
.segment "VECTORS"
.word nmi,reset,nmi
