;;; -*- mode: asm; mode: flyspell-prog; -*-
        include "mc68hc08az0.inc"

;;; MC6850 Asynchronous Communication Interface Adapter
ACIA:   equ     $FFE0
        include "../mc6800/mc6850.inc"

        org     $80
;;; Working space for arith_ffp.inc, past ffp.asm's
vCase:  rmb     2               ; a case: its routine
vA:     rmb     4
vB:     rmb     4
vR:     rmb     2

        org     VEC_SWI
        fdb     VEC_SWI         ; for halt to system

        org     VEC_RESET
        fdb     initialize

        org     $1000
stack:  equ     *
initialize:
        ldhx    #stack
        txs
        clrh                    ; page 0 for ,X
        lda     #CDS_RESET_gc   ; Master reset
        sta     ACIA_control
        lda     #WSB_8N1_gc     ; 8 bits + No Parity + 1 Stop Bits
                                ; Transmit, Receive interrupts disabled
        sta     ACIA_control

        jsr     arith_ffp
        swi                     ; halt to system

        include "../mc6805/arith_ffp.inc"

        include "ffp.asm"       ; the library, at FFP
