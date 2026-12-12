;;; -*- mode: asm; mode: flyspell-prog; -*-
        cpu     68hc05
        include "../mc6805/ffp_entry.inc"

;;; ../mc6805/ffp.inc with FMUL by MUL as firmware, entered through a
;;; jump table at FFP in ffp_entry.inc's order. fmandel_ffp loads it
;;; off the SD card as mc68hc05/ffp.s19.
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

        include "../mc6805/ffp.inc"
        include "ffp_fmul.inc"
