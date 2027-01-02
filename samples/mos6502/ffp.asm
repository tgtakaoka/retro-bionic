;;; -*- mode: asm; mode: flyspell-prog; -*-
        cpu     6502
        .include "ffp_entry.inc"

;;; ffp.inc as firmware, entered through a jump table at FFP in
;;; ffp_entry.inc's order, its tables of quarter squares at a page
;;; boundary after it. fmandel_ffp loads it off the SD card as
;;; mos6502/ffp.s19.
        *=      FFP
        jmp     ffp_fadd
        jmp     ffp_fsub
        jmp     ffp_fmul
        jmp     ffp_fdiv
        jmp     ffp_fcmp
        jmp     ffp_flti
        jmp     ffp_fltl
        jmp     ffp_fixi
        jmp     ffp_fixl

        .include "ffp.inc"

        *=      $4800
        .include "qsquare.inc"
