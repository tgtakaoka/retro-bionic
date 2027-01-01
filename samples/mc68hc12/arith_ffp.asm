;;; -*- mode: asm; mode: flyspell-prog; -*-
        include "mc68hc912bd.inc"

;;; MC6850 Asynchronous Communication Interface Adapter
ACIA:   equ     $DF00
        include "../mc6800/mc6850.inc"

stack:  equ     STACK_TOP           ; SP points at the last byte pushed

        org     VEC_SWI
        fdb     VEC_SWI         ; for halt to system

        org     VEC_RESET
        fdb     initialize

        org     CODE_ORG
initialize:
        lds     #stack
        ldaa    #CDS_RESET_gc   ; Master reset
        staa    ACIA_control
        ldaa    #WSB_8N1_gc     ; 8 bits + No Parity + 1 Stop Bits
                                ; Transmit, Receive interrupts disabled
        staa    ACIA_control

        jsr     arith_ffp
        swi

        include "arith_ffp.inc"

        include "ffp.asm"       ; the library, at FFP
