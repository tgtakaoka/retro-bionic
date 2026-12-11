;;; -*- mode: asm; mode: flyspell-prog; -*-
;;; fmandel_z8070's floating point: fpe.inc's trap shim, which `make
;;; fmandel_z8070` links with Zilog's emulator, FPE.O, at 5000H into
;;; z8070_fpe.hex, for L to load off the SD card. fmandel_z8070.asm's
;;; FPE_ENTRY is its address.
        include "z8002.inc"
        include "fpesys.inc"

        org     6400H           ; past FPE.O
        include "fpe.inc"
