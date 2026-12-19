;;; -*- mode: asm; mode: flyspell-prog; -*-
;;; samples/arith/fmandel.c in float, by calls to our own fast floating
;;; point, ffp.hex, which L loads off the SD card.
        include "ns32016.inc"
        include "ffp_entry.inc"
        include "../mc6800/mc6850.inc"
        include "vectors.inc"

stack:  equ     0x1000

        org     0x20
dispatch:
        .word   module, isr_nvi ; NVI
        .space  4*(VEC_BPT-1)
        .word   module, halt_to_system ; BPT

        org     0x100
init:
        lprd    sp, stack
        lprd    intbase, dispatch
        lprw    mod, module
        setcfg  []
        bsr     init_io
        bispsrw PSR_I           ; enable interrupt

loop:
        bsr     fmandel
        bsr     newline
        bsr     queue_wait_empty
        br      loop

        include "fmandel_ffp.inc"
        include "io.inc"
