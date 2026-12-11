;;; -*- mode: asm; mode: flyspell-prog; -*-
        include "z86.inc"

;;; Zilog's Z8 floating point library as firmware at 3000, entered
;;; through a jump table in z8fp_entry.inc's order. The fmandel casts
;;; load it from the SD card as z86/z8fp.hex.
        org     %3000
        jp      z8fpFlo
        jp      z8fpInt
        jp      z8fpNorm
        jp      z8fpAdd
        jp      z8fpSub
        jp      z8fpMul
        jp      z8fpDiv

        include "../z8/z8fp.inc"

        end
