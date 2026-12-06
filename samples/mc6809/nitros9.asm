;;; -*- mode: asm; mode: flyspell-prog; -*-
        include "mc6809.inc"

;;; NitrOS-9 Level 1's bootstrap: U or L loads it, with nitros9d0.dsk
;;; mounted as D0, and R then G boots the kernel track off that disk.
        org     $1000
stack:  equ     *
lsn0:   equ     $1100           ; a page of its own for the DMA

        org     VEC_RESET
        fdb     boot

        org     $1000
        include "nitros9.inc"
