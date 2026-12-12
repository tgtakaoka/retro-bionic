;;; -*- mode: asm; mode: flyspell-prog; -*-
        cpu     z80
        include "ffp_entry.inc"

;;; ffp.inc as firmware, entered through a jump table at FFP in
;;; ffp_entry.inc's order. fmandel_ffp loads it off the SD card as
;;; z80/ffp.hex.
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

        include "ffp.inc"
        include "ffp_fmul.inc"
        include "ffp_mul.inc"
        include "ffp_misc.inc"

        end
