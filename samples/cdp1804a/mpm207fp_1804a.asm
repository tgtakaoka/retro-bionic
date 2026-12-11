;;; -*- mode: asm; mode: flyspell-prog; -*-
        cpu     1804A
        option  "smart-branch", "on"
        include "cdp1802.inc"
        include "mpm207fp_entry.inc"

;;; mpm207fp as CDP1804A firmware, entered through a jump table at MPM207FP in
;;; mpm207fp_entry.inc's order. The fmandel casts load it from the SD
;;; card as cdp1804a/mpm207fp_1804a.hex.
        org     MPM207FP
        option  "smart-branch", "off"
        lbr     fadd
        lbr     fsub
        lbr     fmpy
        lbr     fflt
        option  "smart-branch", "on"

        include "mpm207fp.inc"
