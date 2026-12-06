;;; -*- mode: asm; mode: flyspell-prog; -*-
;;; CP/M-86 1.1 cold boot: L i8086/cpm86.hex loads this and mounts
;;; cpm86a.dsk as A: and cpm86b.dsk as B:. As DRI's loader does, it
;;; finds CPM.SYS in user 0 of A:, an 8 MB hd8, loads the command file's
;;; code group at its address and enters the BIOS's INIT, at 2500H in
;;; that segment. It sits above the system in segment F000H, and the
;;; reset vector comes here, so a reset boots CP/M-86 again.
        cpu     8086
        include "cpm86.inc"
        include "usart.inc"
DISK:   equ     50H
        include "../i8080/sector_disk.inc"

FORMAT_HD8:     equ     1       ; the format DRIVE reads back
SECTOR:         equ     128
;;; hd8: 2 system tracks of 256 sectors, 8K blocks of 64 records, EXM 3,
;;; 1024 directory entries in the data area's first 256 records.
OFF:            equ     2
BLOCK_RECORDS:  equ     64
EXM:            equ     3
DIR_RECORDS:    equ     256
;;; A directory entry: user, name, type, EX, S1, S2, RC, then eight
;;; 16-bit block numbers.
DIR_EX:         equ     12
DIR_S2:         equ     14
DIR_RC:         equ     15
DIR_BLOCKS:     equ     16
;;; The command file's first group descriptor: its form, 1 for code,
;;; then its length in paragraphs and its segment.
CMD_FORM:       equ     0
CMD_LENGTH:     equ     1
CMD_BASE:       equ     3

buffer:         equ     0FD80H  ; a sector
blocks:         equ     buffer-16
records:        equ     blocks-2
dma:            equ     records-4
stack:          equ     dma

        org     0FE00H
boot:
        cli
        cld
        mov     ax, cs
        mov     ds, ax
        mov     es, ax
        mov     ss, ax
        mov     sp, stack
        mov     ah, RX_EN_TX_EN
        call    init_usart
        mov     bx, no_disk
        in      al, DISK_MOUNTED
        test    al, 1
        jz      fail
        xor     al, al
        out     DISK_DRIVE, al
        in      al, DISK_DRIVE
        and     al, 0F0H
        cmp     al, FORMAT_HD8 << 4
        jne     fail

;;; CPM.SYS's first entry: user 0, extent 0.
        mov     word ptr [dma], buffer
        mov     word ptr [dma+2], SYSSEG >> 12
        xor     dx, dx
find:
        call    read
        mov     si, buffer
find_entry:
        call    match
        je      found
        add     si, 32
        cmp     si, buffer+SECTOR
        jb      find_entry
        inc     dx
        cmp     dx, DIR_RECORDS
        jb      find
        mov     bx, no_system

;;; Prints the message at BX and halts.
fail:
        in      al, USARTS
        test    al, ST_TxRDY_bm
        jz      fail
        mov     al, [bx]
        or      al, al
        jz      halt
        out     USARTD, al
        inc     bx
        jmp     fail
halt:
        hlt
        jmp     halt

found:
        mov     al, [si+DIR_EX]
        and     ax, EXM
        mov     cl, 7
        shl     ax, cl
        mov     bl, [si+DIR_RC]
        xor     bh, bh
        add     ax, bx
        mov     [records], ax
        add     si, DIR_BLOCKS
        mov     di, blocks
        mov     cx, 8
        rep movsw

;;; The header record, then the code group's records at its segment.
        xor     ax, ax
        call    locate
        call    read
        mov     bx, bad_system
        cmp     byte ptr [buffer+CMD_FORM], 1
        jne     fail
        mov     ax, [buffer+CMD_BASE]
        or      ax, ax
        jz      fail
        push    ax                      ; for the jump to INIT
        mov     cl, 4
        rol     ax, cl
        mov     dx, ax
        and     ax, 0FFF0H
        and     dx, 000FH
        mov     [dma], ax
        mov     [dma+2], dx
        mov     cx, [buffer+CMD_LENGTH]
        add     cx, SECTOR/16-1
        shr     cx, 1
        shr     cx, 1
        shr     cx, 1                   ; records
        mov     ax, 1
load:
        push    ax
        push    cx
        call    locate
        call    read
        add     word ptr [dma], SECTOR
        adc     word ptr [dma+2], 0
        pop     cx
        pop     ax
        inc     ax
        loop    load
        mov     ax, BIOS
        push    ax
        retf

;;; ZF when the entry at SI is CPM.SYS's first, in user 0.
match:
        push    si
        mov     di, cpm_sys
        mov     cx, 12
match_name:
        lodsb
        and     al, 7FH                 ; attributes
        cmp     al, [di]
        jne     match_end
        inc     di
        loop    match_name
        test    byte ptr [si+DIR_EX-12], 1FH & ~EXM
        jnz     match_end
        test    byte ptr [si+DIR_S2-12], 3FH
match_end:
        pop     si
        ret

;;; DX=the data area record of CPM.SYS's record AX.
locate:
        cmp     ax, [records]
        jae     short_system
        mov     bx, ax
        mov     cl, 6
        shr     bx, cl
        shl     bx, 1
        mov     dx, [bx+blocks]
        shl     dx, cl
        and     ax, BLOCK_RECORDS-1
        add     dx, ax
        ret
short_system:
        mov     bx, bad_system
        jmp     fail

;;; Reads the data area's record DX to the linear address at dma.
read:
        mov     al, dh
        add     al, OFF
        out     DISK_TRACK, al
        mov     al, dl
        out     DISK_SECTOR, al
        mov     ax, [dma]
        out     DISK_DMAL, al
        mov     al, ah
        out     DISK_DMAH, al
        mov     al, [dma+2]
        out     DISK_DMAX, al
        mov     al, CMD_READ
        out     DISK_COMMAND, al
        in      al, DISK_COMMAND
        or      al, al
        jnz     disk_error
        ret
disk_error:
        mov     bx, read_error
        jmp     fail

        include "init_usart.inc"

cpm_sys:
        db      0, 'CPM     SYS'
no_disk:
        db      0DH, 0AH, 'No hd8 A:', 0DH, 0AH, 0
no_system:
        db      0DH, 0AH, 'No CPM.SYS', 0DH, 0AH, 0
bad_system:
        db      0DH, 0AH, 'Bad CPM.SYS', 0DH, 0AH, 0
read_error:
        db      0DH, 0AH, 'Read error', 0DH, 0AH, 0

        org     0FFF0H
        jmpf    SYSSEG:boot

        end
