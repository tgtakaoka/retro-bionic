;;; -*- mode: asm; mode: flyspell-prog; -*-
        cpu     8086

;;; Zilog's Z8 floating point library, ported to the 8086, as firmware
;;; at 3000H, entered through a jump table in z8fp_entry.inc's order.
;;; The fmandel_z8fp cast loads it from the SD card as i8086/z8fp.hex.
        org     3000H
        jmp     z8fpFlo
        align   4
        jmp     z8fpInt
        align   4
        jmp     z8fpNorm
        align   4
        jmp     z8fpAdd
        align   4
        jmp     z8fpSub
        align   4
        jmp     z8fpMul
        align   4
        jmp     z8fpDiv

        include "z8fp_i8086.inc"

        end
