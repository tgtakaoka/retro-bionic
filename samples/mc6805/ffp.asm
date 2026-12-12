;;; -*- mode: asm; mode: flyspell-prog; -*-
        cpu     6805
        include "ffp_entry.inc"

;;; ffp.inc with FMUL by quarter squares as firmware, entered through a
;;; jump table at FFP in ffp_entry.inc's order. fmandel_ffp loads it
;;; off the SD card as mc6805/ffp.s19.
        org     FFP
        jmp     ffp_fadd
        jmp     ffp_fsub
        jmp     ffp_fmul
        jmp     ffp_fdiv
        jmp     ffp_fcmp
        jmp     ffp_flti
        jmp     ffp_fltl
        jmp     ffp_fixi
        jmp     ffp_fixl

        include "ffp.inc"
        include "ffp_fmul.inc"

;;; Past the program at 1000 and the ACIA at 17F8
        org     $1800
        include "ffp_qsq.inc"
