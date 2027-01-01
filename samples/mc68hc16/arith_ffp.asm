;;; -*- mode: asm; mode: flyspell-prog; -*-
        include "mc68hc16z.inc"

;;; MC6850 Asynchronous Communication Interface Adapter at $FFE00:
;;; reached as ACIA_xxx,Z with ZK:IZ pointing at it.
ACIA_BASE:      equ     $FFE00
ACIA:           equ     0
        include "../mc6800/mc6850.inc"

stack:  equ     $1000-2         ; PSHM stores at SP, then decrements it

        org     VEC_SWI
        fdb     VEC_SWI         ; for halt to system

        org     VEC_RESET
        fdb     (ACIA_BASE>>16)<<8 ; ZK:SK:PK: Z in the ACIA's bank
        fdb     initialize
        fdb     stack
        fdb     ACIA_BASE&$FFFF ; IZ

        org     $0200
initialize:
        clrb
        tbek                    ; data, X and Y in bank 0
        tbxk
        tbyk
        lds     #stack
        ldaa    #CDS_RESET_gc   ; Master reset
        staa    ACIA_control,z
        ldaa    #WSB_8N1_gc     ; 8 bits + No Parity + 1 Stop Bits
                                ; Transmit, Receive interrupts disabled
        staa    ACIA_control,z

        jsr     arith_ffp
        swi

        include "arith_ffp.inc"

        include "ffp.asm"       ; the library, at FFP
