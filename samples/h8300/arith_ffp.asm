;;; -*- mode: asm; mode: flyspell-prog; -*-
        include "ffp.asm"       ; the library, at FFP, and h8300.inc

;;; Exception vectors, as in hd6413238.inc
VEC_RESET:      equ     $0000
VEC_HALT:       equ     $0004   ; JSR @@VEC_HALT halts to system

;;; MC6850 Asynchronous Communication Interface Adapter
ACIA:   equ     $FF80
        include "../mc6800/mc6850.inc"

stack:  equ     $1000

        org     VEC_RESET
        .data.w initialize

        org     $1000
initialize:
        mov.w   #stack, sp
        jsr     @init_acia
        jsr     @arith_ffp
halt_to_system:
        jsr     @@VEC_HALT      ; halt to system

        include "acia.inc"
        include "arith_ffp.inc"

;;; Local Variables:
;;; mode: asm
;;; End:
;;; vim: set ft=asm et ts=4 sw=4:
