;;; -*- mode: asm; mode: flyspell-prog; -*-
;;; NitrOS-9's bootstrap, the part a CoCo's DOS command plays: reads the
;;; kernel track off drive 0 of the debugger's RAM disk and starts it.
;;; The kernel track is track 34, at LSN 34 x sectors per track x sides
;;; as LSN0 describes the disk, where NitrOS-9's os9gen puts it. Its 18
;;; sectors are Krn, KrnP2, Init and Boot for $E000, and REL with the
;;; hardware vectors for $FF00; REL's reset vector starts the kernel,
;;; and Boot then loads OS9Boot, the file LSN0 points at.

;;; RAM disk (debugger/ram_disk.h)
DISK:           equ     $DF10
DISK_drive:     equ     DISK+0
DISK_lsn:       equ     DISK+1          ; 24 bits, high byte first
DISK_addr:      equ     DISK+4
DISK_command:   equ     DISK+6
DISK_status:    equ     DISK+6
DISK_intr:      equ     DISK+7
DISK_count:     equ     DISK+8
CMD_READ_gc:    equ     1
STATUS_ERROR_gm:        equ     %00001110

;;; LSN0 (NitrOS-9's rbf.d)
DD_TKS:         equ     $03             ; sectors per track
DD_FMT:         equ     $10             ; bit 0: double sided
FMT_SIDES_bm:   equ     %00000001

BOOT_TRACK:     equ     34
TRACK_SECTORS:  equ     18
KERNEL:         equ     $E000           ; Krn.Start
REL:            equ     $FF00
M_ID:           equ     $87CD           ; module sync bytes

boot:
        orcc    #CC_IRQ|CC_FIRQ
        lds     #stack
        clr     DISK_intr       ; DONE raises nothing: polled
        clr     DISK_drive
        lda     #1
        sta     DISK_count
        ldx     #0
        ldy     #lsn0
        bsr     read_sector
;;; Track 34's LSN: 34, or 68 on two sides, times sectors per track.
        lda     #BOOT_TRACK
        ldb     lsn0+DD_FMT
        andb    #FMT_SIDES_bm
        beq     boot_lsn
        lsla
boot_lsn:
        ldb     lsn0+DD_TKS
        mul
        tfr     d,x
        ldy     #KERNEL
        ldb     #TRACK_SECTORS-1
boot_kernel:
        pshs    b
        bsr     read_sector
        leax    1,x
        leay    256,y
        puls    b
        decb
        bne     boot_kernel
        ldy     #REL            ; the last sector
        bsr     read_sector
        ldd     KERNEL
        cmpd    #M_ID           ; no kernel track on the disk
        bne     halt_to_system
        jmp     [VEC_RESET]     ; REL

;;; Reads sector X (bits 15-0) to Y; halts on an error.
read_sector:
        clr     DISK_lsn
        stx     DISK_lsn+1
        sty     DISK_addr
        lda     #CMD_READ_gc
        sta     DISK_command
read_wait:
        lda     DISK_status
        bpl     read_wait       ; until DONE
        clr     DISK_command    ; acknowledge
        bita    #STATUS_ERROR_gm
        bne     halt_to_system
        rts

halt_to_system:
        ldx     #VEC_SWI
        stx     VEC_SWI
        swi                     ; halt to system
