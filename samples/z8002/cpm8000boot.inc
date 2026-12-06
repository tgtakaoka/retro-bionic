;;; -*- mode: asm; mode: flyspell-prog; -*-
;;; CP/M-8000's cold boot on the Z8002, which U or L loads: reads A:'s
;;; CPM.SYS, the BIOS and the kernel, to where they run and enters the
;;; BIOS's cold boot. It runs in the TPA, below the system.
        include "cpm8000.inc"

BOOT:           equ     0100H
SYS_BASE:       equ     BIOS_ORG
SYS_END:        equ     10000H

;;; The reset vector: the debugger serves the FCW itself. A program
;;; loaded at 0 overwrites it, so load the cold boot again before R.
        org     ORG_RESET
        word    0
        word    FCW_SN
        word    boot

        org     BOOT
boot:
        ld      r15, #BOOT
        call    load_system
        jp      z, COLD
        halt
        include "cpm8000load.inc"
