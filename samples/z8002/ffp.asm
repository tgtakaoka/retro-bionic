;;; -*- mode: asm; mode: flyspell-prog; -*-
        include "z8002.inc"
        include "ffp_entry.inc"

;;; ffp.inc as firmware, entered through a jump table at FFP in
;;; ffp_entry.inc's order. fmandel_ffp loads it off the SD card as
;;; z8002/ffp.hex.
        org     FFP
        jp      ffp_fadd
        jp      ffp_fsub
        jp      ffp_fmul
        jp      ffp_fdiv
        jp      ffp_fcmp
        jp      ffp_flti
        jp      ffp_fltl
        jp      ffp_fixi
        jp      ffp_fixl

        include "ffp.inc"
