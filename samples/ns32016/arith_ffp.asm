;;; -*- mode: asm; mode: flyspell-prog; -*-
        include "ffp.asm"       ; the library, at FFP, and ns32016.inc
        include "../mc6800/mc6850.inc"
        include "vectors.inc"

stack:  equ     0x1000

        org     0x20
dispatch:
        .space  4*VEC_BPT
        .word   module, halt_to_system ; BPT

        org     0x100
init:
        lprd    sp, stack
        lprd    intbase, dispatch
        lprw    mod, module
        setcfg  []
        movb    CDS_RESET_gc, @ACIA_control ; Master reset
        movb    WSB_8N1_gc, @ACIA_control   ; 8 bits + No Parity + 1 Stop Bits

        bsr     arith_ffp
halt_to_system:
        bpt

;;; Put character
;;; @param R0
putchar:
        tbitb   1, @ACIA_status ; TDRE
        bfc     putchar
        movb    r0, @ACIA_data
        ret     0

newline:
        save    [r0]
        movb    0x0D, r0
        bsr     putchar
        movb    0x0A, r0
        bsr     putchar
        restore [r0]
        ret     0

putspace:
        save    [r0]
        movb    ' ', r0
        bsr     putchar
        restore [r0]
        ret     0

        include "arith_ffp.inc"
