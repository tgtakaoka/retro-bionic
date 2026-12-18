;;; -*- mode: asm; mode: flyspell-prog; -*-
        include "h8500.inc"
        include "ffp_entry.inc"
FFP_AT: equ     FFP

;;; ffp.inc as firmware, entered through a jump table at FFP in
;;; ffp_entry.inc's order. fmandel_ffp loads it off the SD card as
;;; h8500/ffp.s19.
        org     FADD
        bra     ffp_fadd
        org     FSUB
        bra     ffp_fsub
        org     FMUL
        bra     ffp_fmul
        org     FDIV
        bra     ffp_fdiv
        org     FCMP
        bra     ffp_fcmp
        org     FLTI
        bra     ffp_flti
        org     FLTL
        bra     ffp_fltl
        org     FIXI
        bra     ffp_fixi
        org     FIXL
        bra     ffp_fixl

        include "ffp.inc"
