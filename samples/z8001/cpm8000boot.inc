;;; -*- mode: asm; mode: flyspell-prog; -*-
;;; CP/M-8000's cold boot on the Z8001, which U or L loads: reads A:'s
;;; CPM.SYS, the PSA, the BIOS and the kernel, to where they run in
;;; segment 0 and enters the system as a reset does, by the PSA's reset
;;; entry. It runs nonsegmented, above the system.
        cpu     z8002
        include "cpm8000.inc"

BOOT:           equ     0F000H
SYS_BASE:       equ     PSA
SYS_END:        equ     BOOT-100H       ; the stack below the cold boot

;;; The reset entry, in segment 0, nonsegmented; the debugger serves the
;;; FCW itself. CPM.SYS's PSA replaces it.
        org     ORG_RESET
        word    0
        word    FCW_SN
        word    0
        word    boot

        org     BOOT
boot:
        ld      r15, #BOOT
        call    load_system
        jr      nz, boot_fail
        ld      r0, ORG_RESET+2         ; the reset entry's FCW
        ld      reset_ps, r0
        ld      r0, ORG_RESET+6         ; and PC offset, in segment 0
        ld      reset_ps+2, r0
        ldps    reset_ps
boot_fail:
        halt
        include "../z8002/cpm8000load.inc"
reset_ps:       equ     dirbuf
