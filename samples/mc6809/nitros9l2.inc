;;; -*- mode: asm; mode: flyspell-prog; -*-
;;; NitrOS-9 Level 2's bootstrap for the board with the MC6829 MMUs:
;;; with I MMU on, U loads it and R resets the MMUs, which then map
;;; every address to page $3FF, the top 2 KB of the kernel block, where
;;; it sits at $FC00; with nitros9l2d0.dsk mounted as D0, G boots.
;;;
;;; It gives the MMUs their key values, maps task 0 block for block
;;; ($0000-$DFFF blocks 0-6, $E000-$FFFF the kernel block $FF), loads
;;; OS9Boot, the file LSN0 points at, so that it ends at $FC00 with Krn
;;; at $E800, points the vectors at Krn's, and enters Krn with OS9Boot's
;;; start in X and its size in Y, as the Pico-Thing's REL does; the
;;; including file's enter_krn jumps to U.

;;; MC6829 MMUs (debugger/mc6809/mmu_mc6829.h): task 0's registers
MMU:            equ     $FE00           ; the access key's task's 32 pages
MMU_kv:         equ     MMU+$40         ; MMU0-MMU7's key values
MMU_access:     equ     MMU+$4A
KERNEL_PAGE:    equ     $3FC            ; the kernel block's first page

;;; The I/O page, physical $1FFF00
ACIA_intr:      equ     $FF02           ; the interrupt name a receive raises
TICK_intr:      equ     $FF09           ; the interrupt name a tick raises
TICK_rate:      equ     $FF0A           ; ticks per second
DISK:           equ     $FF10           ; RAM disk (debugger/ram_disk.h)
DISK_drive:     equ     DISK+0
DISK_lsn:       equ     DISK+1          ; 24 bits, high byte first
DISK_addr:      equ     DISK+4          ; buffer bits 15-0
DISK_command:   equ     DISK+6
DISK_status:    equ     DISK+6
DISK_intr:      equ     DISK+7
DISK_count:     equ     DISK+8
DISK_addrx:     equ     DISK+9          ; buffer bits 23-16
CMD_READ_gc:    equ     1
STATUS_ERROR_gm:        equ     %00001110
IRQ_NAME:       equ     $F8
TICKS:          equ     60

;;; LSN0 (NitrOS-9's rbf.d)
DD_BT:          equ     $15             ; OS9Boot's LSN, 24 bits
DD_BSZ:         equ     $18             ; OS9Boot's size

;;; The bootfile and Krn (bionicl2.d, os9.d)
BT_END:         equ     $FC00
BT_START:       equ     $E800           ; Krn
BT_LOW:         equ     $4000           ; the lowest start the kernel takes
M_ID:           equ     $87CD           ; module sync bytes
M_SIZE:         equ     2
M_EXEC:         equ     9
SWI_STACK:      equ     14              ; "REGISTER STACK" after Krn's emod
VECTORS:        equ     6               ; Krn's BRA stubs, SWI3 to NMI

;;; Below OS9Boot, in block 0, which Krn clears.
stack:          equ     $1000
lsn0:           equ     $1100           ; a page of its own for the DMA
bt_start:       equ     $1200
bt_size:        equ     $1202
bt_pages:       equ     $1204

boot:
        orcc    #CC_IRQ|CC_FIRQ
;;; Key values 7 to 1 to MMU7 to MMU1, the data sheet's example 1.
        ldx     #MMU_kv+8
        lda     #7
boot_kv:
        sta     ,-x
        deca
        bne     boot_kv
;;; Task 0: pages 0-27 as they are, 28-31 the kernel block's; then MMU0
;;; lets go of page $3FF.
        clr     MMU_access
        ldx     #MMU
        ldd     #0
boot_map:
        std     ,x++
        incb
        cmpb    #28
        bne     boot_map
        ldd     #KERNEL_PAGE
boot_kernel:
        std     ,x++
        incb
        cmpx    #MMU+64
        bne     boot_kernel
        clr     MMU_kv
        lds     #stack
;;; The devices' interrupts, as the kernel's drivers expect them.
        lda     #IRQ_NAME
        sta     ACIA_intr
        sta     TICK_intr
        lda     #TICKS
        sta     TICK_rate
        clr     DISK_intr       ; DONE raises nothing: polled
        clr     DISK_drive
        lda     #1
        sta     DISK_count
        ldx     #0
        ldy     #lsn0
        lbsr    read_sector
;;; OS9Boot, whole pages, so that it ends at BT_END.
        ldd     lsn0+DD_BSZ
        lbeq    halt_to_system  ; no bootfile
        std     bt_size
        tstb
        beq     boot_pages
        inca                    ; a part page
boot_pages:
        sta     bt_pages
        clrb
        pshs    d
        ldd     #BT_END
        subd    ,s++
        cmpd    #BT_LOW
        lblo    halt_to_system  ; too big
        std     bt_start
        tfr     d,y
        tst     lsn0+DD_BT
        lbne    halt_to_system  ; past LSN 65535
        ldx     lsn0+DD_BT+1
boot_load:
        lbsr    read_sector
        leax    1,x
        leay    256,y
        dec     bt_pages
        bne     boot_load
;;; Krn at BT_START; its BRA stubs follow emod and "REGISTER STACK",
;;; "63" too on an HD6309 kernel, and $55.
        ldy     #BT_START
        ldd     ,y
        cmpd    #M_ID
        lbne    halt_to_system  ; no Krn there
        ldd     M_SIZE,y
        leax    d,y
        leax    SWI_STACK,x
        ldd     ,x
        cmpd    #'6'*256+'3'
        bne     boot_stubs
        leax    2,x
boot_stubs:
        leax    1,x
        ldu     #VEC_SWI3
        ldb     #VECTORS
boot_vectors:
        stx     ,u++
        leax    3,x
        decb
        bne     boot_vectors
;;; Page 0 cleared, as REL clears it for the kernel: the HD6309's
;;; Krn clears from $0100 on.
        ldx     #0
        clra
        clrb
boot_page0:
        std     ,x++
        cmpx    #$100
        bne     boot_page0
        tfr     a,dp
        ldd     M_EXEC,y
        leau    d,y
        ldx     bt_start
        ldy     bt_size
        bra     enter_krn       ; the CPU's own way in

;;; Reads sector X (bits 15-0) to Y in task 0: $E000-$FFFF is the
;;; kernel block, physical $1FE000 on, the rest is block for block.
read_sector:
        clr     DISK_lsn
        stx     DISK_lsn+1
        clra
        cmpy    #$E000
        blo     read_low
        lda     #$1F
read_low:
        sta     DISK_addrx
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
