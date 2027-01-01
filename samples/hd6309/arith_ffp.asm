;;; -*- mode: asm; mode: flyspell-prog; -*-
        include "hd6309.inc"

;;; MC6850 Asynchronous Communication Interface Adapter
ACIA:   equ     $DF00
        include "../mc6800/mc6850.inc"

        org     $1000
stack:  equ     *-1             ; from MC6800, whose push is post-decrement

        org     VEC_SWI
        fdb     VEC_SWI         ; for halt to system

        org     VEC_RESET
        fdb     initialize

        org     $0100
initialize:
        ldmd    #1              ; 6309 native mode
        lds     #stack
        lda     #CDS_RESET_gc   ; Master reset
        sta     ACIA_control
        lda     #WSB_8N1_gc     ; 8 bits + No Parity + 1 Stop Bits
                                ; Transmit, Receive interrupts disabled
        sta     ACIA_control

        jsr     arith_ffp
        swi                     ; halt to system

        include "../mc6809/arith_ffp.inc"

        include "ffp.asm"       ; the library, at FFP
