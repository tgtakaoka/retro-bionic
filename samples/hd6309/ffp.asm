;;; -*- mode: asm; mode: flyspell-prog; -*-
        cpu     6309
        include "../mc6809/ffp_entry.inc"

;;; Our own fast floating point for the HD6309 as firmware, entered
;;; through a jump table at FFP in ../mc6809/ffp_entry.inc's order:
;;; FADD, FSUB and FMUL in HD6309 code, the rest the MC6809's.
;;; fmandel_ffp loads it off the SD card as hd6309/ffp.s19.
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
        include "../mc6809/ffp_misc.inc"
