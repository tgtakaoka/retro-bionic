;;; -*- mode: asm; mode: flyspell-prog; -*-
        include "ns32016.inc"
        include "ffp_entry.inc"

;;; ffp.inc as firmware, entered through a jump table at FFP in
;;; ffp_entry.inc's order. fmandel_ffp loads it off the SD card as
;;; ns32016/ffp.hex.
        org     FADD
        br      ffp_fadd
        org     FSUB
        br      ffp_fsub
        org     FMUL
        br      ffp_fmul
        org     FDIV
        br      ffp_fdiv
        org     FCMP
        br      ffp_fcmp
        org     FLTI
        br      ffp_flti
        org     FLTL
        br      ffp_fltl
        org     FIXI
        br      ffp_fixi
        org     FIXL
        br      ffp_fixl

        include "ffp.inc"
