;;; -*- mode: asm; mode: flyspell-prog; -*-
        .include "mos6502.inc"

;;; MC6850 Asynchronous Communication Interface Adapter
ACIA    =       $DF00
        .include "mc6850.inc"

        *=      VEC_RESET
        .word   initialize

;;; Working space for arith_ffp.inc, below ffp.asm's FPA at $60
        *=      $20
vCase:  *=      *+2
vB:     *=      *+4
vR:     *=      *+2
vPtr:   *=      *+2

        *=      $1000
stack   =       $01FF
initialize:
        ldx     #stack & $FF
        txs
        cld                     ; D is undefined after reset
        lda     #CDS_RESET_gc   ; Master reset
        sta     ACIA_control
        lda     #WSB_8N1_gc     ; 8 bits + No Parity + 1 Stop Bits
                                ; Transmit, Receive interrupts disabled
        sta     ACIA_control

        jsr     arith_ffp
        brk
        .byte   0               ; halt to system

        .include "arith_ffp.inc"

        .include "ffp.asm"      ; the library, at FFP
