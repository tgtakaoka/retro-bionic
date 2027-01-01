*** -*- mode: asm; mode: flyspell-prog; -*-
        include "ffp.asm"       the library, at FFP, and tms9900.inc

        *** MC6850 Asynchronous Communication Interface Adapter
ACIA:   equ     >0080
        include "mc6850.inc"

        org     VEC_RESET
        data    workspace
        data    initialize

        org     VEC_XOP15
        data    VEC_XOP15       for halt to system
        data    VEC_XOP15

        org     >0100
workspace:
        bss     2*16

        org     >2000
stack:          equ     $

hibyte: function v,(v)*256      Hi byte constant

        org     >0200
initialize:
        li      R10, stack      R10 is the stack pointer, grows down
        * Initialize ACIA
        li      R0, hibyte(CDS_RESET_gc)        Master reset
        movb    R0, @ACIA_control
        li      R0, hibyte(WSB_8N1_gc)          8 bits + No Parity + 1 Stop Bits
        movb    R0, @ACIA_control
        bl      @arith_ffp
        xop     R15,15          halt to system

        include "arith_ffp.inc"
