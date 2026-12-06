;;; -*- mode: asm; mode: flyspell-prog; -*-
        include "hd6309.inc"

;;; NitrOS-9 Level 1's bootstrap: U or L loads it, with nitros9d0.dsk
;;; mounted as D0, and R then G boots the kernel track off that disk.
;;; It runs in emulation mode; REL switches to native.
        org     $1000
stack:  equ     *
lsn0:   equ     $1100           ; a page of its own for the DMA

        org     VEC_RESET
        fdb     boot

        org     $1000
        include "../mc6809/nitros9.inc"
