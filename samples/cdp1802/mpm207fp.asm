;;; -*- mode: asm; mode: flyspell-prog; -*-
        cpu     1802
        option  "smart-branch", "on"
        include "cdp1802.inc"
        include "mpm207fp_entry.inc"

;;; mpm207fp as firmware, entered through a jump table at MPM207FP in
;;; mpm207fp_entry.inc's order. The fmandel casts load it from the SD
;;; card as cdp1802/mpm207fp.hex.
        org     MPM207FP
        option  "smart-branch", "off"
        lbr     fadd
        lbr     fsub
        lbr     fmpy
        lbr     fflt
        option  "smart-branch", "on"

        include "mpm207fp.inc"
