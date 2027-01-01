;;; -*- mode: asm; mode: flyspell-prog; -*-
        include "mc6801.inc"

;;; MC6850 Asynchronous Communication Interface Adapter
ACIA:   equ     $DF00
        include "../mc6800/mc6850.inc"

        org     $40
;;; Working space for arith_ffp.inc, below ffp.asm's FPA at $60
vCase:  rmb     2
vB:     rmb     4
vR:     rmb     2

        org     $1000
stack:  equ     *-1             ; MC6801's SP is post-decrement/pre-increment

        org     $FFF6           ; MC68HC11 SWI
        fdb     $FFF6

        org     VEC_SWI
        fdb     VEC_SWI         ; for halt to system

        org     VEC_RESET
        fdb     initialize

        org     $0100
initialize:
        lds     #stack
        ldaa    #CDS_RESET_gc   ; Master reset
        staa    ACIA_control
        ldaa    #WSB_8N1_gc     ; 8 bits + No Parity + 1 Stop Bits
                                ; Transmit, Receive interrupts disabled
        staa    ACIA_control

        jsr     arith_ffp
        swi

        include "../mc6800/arith_ffp.inc"

        include "ffp.asm"       ; the library, at FFP
