;;; -*- mode: asm; mode: flyspell-prog; -*-
        cpu     6809
        include "mc6809.inc"

;;; NitrOS-9 Level 2's bootstrap for the MC6809 with the MC6829 MMUs.
        org     VEC_RESET
        fdb     boot

        org     $FC00
        include "nitros9l2.inc"
enter_krn:
        jmp     ,u
