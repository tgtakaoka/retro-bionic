;;; -*- mode: asm; mode: flyspell-prog; -*-
        cpu     68hc08
        include "ffp_entry.inc"

;;; ffp.inc with ../mc68hc05's FMUL by MUL as firmware at 4000, in the
;;; MC68HC08AZ0's external RAM, entered through a jump table at FFP in
;;; ffp_entry.inc's order.
;;; fmandel_ffp loads it off the SD card as mc68hc08/ffp.s19.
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
        include "../mc68hc05/ffp_fmul.inc"
