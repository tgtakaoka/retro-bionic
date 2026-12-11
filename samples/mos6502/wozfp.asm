;;; -*- mode: asm; mode: flyspell-prog; -*-
        cpu     6502
        .include "wozfp_entry.inc"

;;; The Rankin/Wozniak floating point routines as firmware at their
;;; listing's addresses, 1D00-1FFF, entered through a jump table at 1C00
;;; in wozfp_entry.inc's order. The fmandel casts load it from the SD
;;; card as mos6502/wozfp.s19.
        *=      WOZFP
        jmp     LOG
        jmp     LOG10
        jmp     EXP
        jmp     FADD
        jmp     FSUB
        jmp     FMUL
        jmp     FDIV
        jmp     FLOAT
        jmp     FIX

        .include "wozfp.inc"
