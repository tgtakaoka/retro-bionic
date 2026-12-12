;;; -*- mode: asm; mode: flyspell-prog; -*-
        cpu     z280
        include "../z80/ffp_entry.inc"

;;; ../z80/ffp.inc as firmware with the Z280's FMUL mantissa product,
;;; ffp_mul.inc, entered through a jump table at FFP in
;;; ../z80/ffp_entry.inc's order. fmandel_ffp loads it off the SD card
;;; as z280/ffp.hex.
        org     FFP
        jp      ffp_fadd
        align   4
        jp      ffp_fsub
        align   4
        jp      ffp_fmul
        align   4
        jp      ffp_fdiv
        align   4
        jp      ffp_fcmp
        align   4
        jp      ffp_flti
        align   4
        jp      ffp_fltl
        align   4
        jp      ffp_fixi
        align   4
        jp      ffp_fixl

        include "../z80/ffp.inc"
        include "../z80/ffp_fmul.inc"
        include "ffp_mul.inc"
        include "../z80/ffp_misc.inc"

        end
