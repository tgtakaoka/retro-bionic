;;; -*- mode: asm; mode: flyspell-prog; -*-
;;; fmandel_z8070's floating point: fpe.inc's trap shim, which `make
;;; fmandel_z8070` links with Zilog's emulator, FPE.O, at <<0>>5000H
;;; into z8070_fpe.hex, for L to load off the SD card.
;;; fmandel_z8070.asm's FPE_ENTRY is its address.
        cpu     z8001
        include "z8001.inc"
        include "../z8002/fpesys.inc"

        org     0100H           ; segment 0, below FPE.O
        include "fpe.inc"
