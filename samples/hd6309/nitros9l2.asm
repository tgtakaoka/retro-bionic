;;; -*- mode: asm; mode: flyspell-prog; -*-
        include "hd6309.inc"

;;; NitrOS-9 Level 2's bootstrap for the HD6309 with the MC6829 MMUs:
;;; it runs in emulation mode and enters Krn in native mode.
        org     VEC_RESET
        fdb     boot

        org     $FC00
        include "../mc6809/nitros9l2.inc"
enter_krn:
        ldmd    #1              ; native mode
        jmp     ,u
