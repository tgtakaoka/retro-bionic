;;; -*- mode: asm; mode: flyspell-prog; -*-
        include "../pdp11/pdp11.inc"
;;; The DCJ11 only: the disk is its board's.
        cpu     j11

;;; RH70 Massbus Controller
RH70    =       176700
        include "rh70.inc"

;;; The RP06 bootstrap: drive 0's first sector to 0, then run it. On the
;;; SD card beside unix_v7.dsk, loading it mounts that disk.
        org     1000
boot:
        reset                   ; drive 0, BA and BAE to 0
        mov     #RH70_CS1, r0
        mov     #CS1_PRESET|CS1_GO_bm, (r0) ; DC and DA to 0
        mov     #-256., RH70_WC-RH70_CS1(r0)
        mov     #CS1_READ|CS1_GO_bm, (r0)
wait:   tstb    (r0)            ; CS1_RDY_bm
        bpl     wait
        clr     pc
