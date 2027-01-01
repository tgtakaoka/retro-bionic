;;; -*- mode: asm; mode: flyspell-prog; -*-
        include "h8300.inc"
        include "ffp_entry.inc"

;;; ffp.inc as firmware, entered through the jump tables in
;;; ffp_entry.inc's order. fmandel_ffp loads it off the SD card as
;;; h8300/ffp.s19.
        org     FADD
        bra     ffp_fadd
        org     FSUB
        bra     ffp_fsub
        org     FMUL
        jmp     @ffp_fmul
        org     FCMP
        bra     ffp_fcmp
        org     FDIV
        jmp     @ffp_fdiv
        org     FLTI
        jmp     @ffp_flti
        org     FLTL
        jmp     @ffp_fltl
        org     FIXI
        jmp     @ffp_fixi
        org     FIXL
        jmp     @ffp_fixl
        include "ffp.inc"
        include "ffp_misc.inc"

;;; Local Variables:
;;; mode: asm
;;; End:
;;; vim: set ft=asm et ts=4 sw=4:
