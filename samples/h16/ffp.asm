;;; -*- mode: asm; mode: flyspell-prog; -*-
        include "h16.inc"
        include "ffp_entry.inc"

;;; ffp.inc as firmware, entered through a jump table at FFP in
;;; ffp_entry.inc's order. fmandel_ffp loads it off the SD card as
;;; h16/ffp.s19.
        org     FADD
        bra.w   ffp_fadd
        org     FSUB
        bra.w   ffp_fsub
        org     FMUL
        bra.w   ffp_fmul
        org     FDIV
        bra.w   ffp_fdiv
        org     FCMP
        bra.w   ffp_fcmp
        org     FLTI
        bra.w   ffp_flti
        org     FLTL
        bra.w   ffp_fltl
        org     FIXI
        bra.w   ffp_fixi
        org     FIXL
        bra.w   ffp_fixl

        include "ffp.inc"
