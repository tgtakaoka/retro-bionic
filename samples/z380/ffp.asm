;;; -*- mode: asm; mode: flyspell-prog; -*-
        cpu     z380
        include "../z80/ffp_entry.inc"

;;; Our own fast floating point as firmware: FADD and FSUB in Z380
;;; code, ffp.inc, FMUL's mantissa product by MULTUW, ffp_mul.inc, and
;;; the rest the Z80's, entered through a jump table at FFP in
;;; ../z80/ffp_entry.inc's order. fmandel_ffp loads it off the SD card
;;; as z380/ffp.hex.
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
        include "../z80/ffp_fmul.inc"
        include "ffp_mul.inc"
        include "../z80/ffp_misc.inc"

        end
