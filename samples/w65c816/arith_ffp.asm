;;; -*- mode: asm; mode: flyspell-prog; -*-
        .include "w65c816.inc"

;;; MC6850 Asynchronous Communication Interface Adapter
ACIA    =       $DF00
        .include "../mos6502/mc6850.inc"

        *=      VEC_RESET
        .word   initialize

;;; Working space for arith_ffp.inc, below ffp.asm's at $60
        *=      $20
vCase:  *=      *+2
vR:     *=      *+2

        *=      $1000
stack   =       *-1
initialize:
        clc
        xce                     ; native mode
        longa   off
        rep     #P_X            ; 16-bit index
        longi   on
        ldx     #stack
        txs
        cld                     ; clear decimal flag
        lda     #CDS_RESET_gc   ; Master reset
        sta     ACIA_control
        lda     #WSB_8N1_gc     ; 8 bits + No Parity + 1 Stop Bits
                                ; Transmit, Receive interrupts disabled
        sta     ACIA_control
        rep     #P_M            ; 16-bit memory
        longa   on

        jsr     arith_ffp
        brk
        .byte   0               ; halt to system

        .include "arith_ffp.inc"

        .include "ffp.asm"      ; the library, at FFP
