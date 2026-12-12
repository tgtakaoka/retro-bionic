;;; -*- mode: asm; mode: flyspell-prog; -*-
        cpu     ins8070
        include "ffp_entry.inc"

;;; ffp.inc as firmware, entered through a jump table at FFP in
;;; ffp_entry.inc's order. fmandel_ffp loads it off the SD card as
;;; ins8070/ffp.hex.
        .=      FFP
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
        include "ffp_misc.inc"
        end
