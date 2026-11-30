;;; -*- mode: asm; mode: flyspell-prog; -*-
        include "../pdp11/pdp11.inc"
;;; The DCJ11 only: the disk is its board's.
        cpu     j11

;;; RH70 Massbus Controller
RH70    =       176700
        include "rh70.inc"

;;; The RP06 bootstrap, as a boot ROM does it: reads drive 0's first
;;; sector to 0 and runs it with R0 the drive and R1 the controller's
;;; address, which 2.11BSD's hpuboot passes on. On the SD card beside
;;; bsd211.dsk, loading it mounts that disk as hp0.
        org     1000
boot:
        reset                   ; drive 0, BA and BAE to 0
        clr     r0              ; drive
        mov     #RH70_CS1, r1
        mov     #CS1_PRESET|CS1_GO_bm, (r1) ; DC and DA to 0
        mov     #-256., RH70_WC-RH70_CS1(r1)
        mov     #CS1_READ|CS1_GO_bm, (r1)
wait:   tstb    (r1)            ; CS1_RDY_bm
        bpl     wait
        clr     pc
