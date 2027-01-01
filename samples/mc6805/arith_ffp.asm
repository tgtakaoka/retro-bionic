;;; -*- mode: asm; mode: flyspell-prog; -*-
        include "mc146805e.inc"
        cpu     6805
        option  pc-bits,16

;;; MC6850 Asynchronous Communication Interface Adapter
ACIA:   equ     $17F8
        include "../mc6800/mc6850.inc"
;;; The COP of the MC68HC08, a mask option. Elsewhere $FFFF is the reset
;;; vector's low byte, which reading and writing back leaves as it is.
COP_RESET:      equ     $FFFF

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
initialize:
        lda     #CDS_RESET_gc   ; Master reset
        sta     ACIA_control
        lda     #WSB_8N1_gc     ; 8 bits + No Parity + 1 Stop Bits
                                ; Transmit, Receive interrupts disabled
        sta     ACIA_control

        jsr     arith_ffp
        swi                     ; halt to system

        include "arith_ffp.inc"

        include "ffp.asm"       ; the library, at FFP

;;; MC68HC05 compatibility
        org     $FFFC
        fdb     $FFFC           ; SWI: halt to system
        fdb     initialize      ; RESET
