;;; -*- mode: asm; mode: flyspell-prog; -*-
;;; Loads A:'s CPM.SYS, as DRI's CPMLDR would: finds user 0's CPM.SYS in
;;; the directory of A:, an hd8 disk, and copies its x.out segment to
;;; SYS_BASE, below SYS_END. Z when it is there, NZ when A: has no hd8
;;; image or no CPM.SYS, or a disk read failed, or CPM.SYS is not an
;;; executable x.out of one segment that fits. Nonsegmented code, in
;;; segment 0 on a Z8001; the disk's DMA reaches the system segment.

        include "../i8080/sector_disk.inc"
;;; hd8: 2 system tracks, then the directory, which fills track 2, 256
;;; sectors of 128 bytes a track from 0, and 8K blocks, 4 a track, which
;;; a directory entry lists as 16-bit numbers, 8 of them.
HD8_FORMAT:     equ     1       ; DRIVE's bits 4-7
HD8_OFF:        equ     2
BLOCK_RECORDS:  equ     64
;;; A directory entry: user, name, type, EX, S1, S2, RC, the blocks.
DIR_EX:         equ     12
DIR_S2:         equ     14
DIR_RC:         equ     15
DIR_BLOCKS:     equ     16
DIR_ENTRY:      equ     32
;;; An x.out header of one segment: the magic, the number of segments,
;;; three lengths, then the segment's number, type and length.
XOUT_MAGIC:     equ     0EE03H  ; non-segmented, executable
XOUT_NSEG:      equ     2
XOUT_SG_LEN:    equ     18
XOUT_HEADER:    equ     20
MAX_RECORDS:    equ     (SYS_END-SYS_BASE+XOUT_HEADER)/128

load_system:
        clrb    rl0
        outb    DISK_DRIVE, rl0         ; A:
        outb    DISK_DMAX, rl0          ; segment 0
        inb     rl0, DISK_MOUNTED
        bitb    rl0, #0
        jr      z, load_fail
        inb     rl0, DISK_DRIVE
        srlb    rl0, #4
        cpb     rl0, #HD8_FORMAT
        jr      ne, load_fail
;;; The directory, a sector at a time, for an entry whose user, name and
;;; type, without attribute bits, are cpm_sys's.
        ldb     rl6, #HD8_OFF
        clrb    rl7
find_sector:
        ld      r1, #dirbuf
        call    read_record
        jr      nz, load_fail
        ld      r2, #dirbuf
        ld      r3, #128/DIR_ENTRY
find_entry:
        ld      r4, r2
        ld      r5, #cpm_sys
        ld      r0, #12
find_compare:
        ldb     rh1, @r4
        andb    rh1, #7FH
        cpb     rh1, @r5
        jr      ne, find_next
        inc     r4, #1
        inc     r5, #1
        djnz    r0, find_compare
        jr      found
find_next:
        add     r2, #DIR_ENTRY
        djnz    r3, find_entry
        incb    rl7, #1
        jr      nz, find_sector
load_fail:
        ldb     rl0, #1
        testb   rl0                     ; NZ
        ret

;;; R9, its records: all in one entry, whose EX counts 16K extents.
found:
        testb   DIR_S2(r2)
        jr      nz, load_fail
        ldb     rl0, DIR_EX(r2)
        cpb     rl0, #3
        jr      ugt, load_fail
        clrb    rh0
        sll     r0, #7
        ld      r9, r0
        ldb     rl0, DIR_RC(r2)
        clrb    rh0
        add     r9, r0
        jr      z, load_fail
        cp      r9, #MAX_RECORDS
        jr      ugt, load_fail
;;; Each block's records in turn, the first, the header's, to recbuf,
;;; the rest straight to where they belong.
        ld      r10, r2
        add     r10, #DIR_BLOCKS
        ld      r11, #recbuf
load_block:
        ld      r0, @r10                ; little-endian
        exb     rl0, rh0
        inc     r10, #2
        ld      r6, r0
        srl     r6, #2
        add     r6, #HD8_OFF            ; RL6 its track
        ld      r7, r0
        and     r7, #3
        sll     r7, #6                  ; RL7 its first sector
        ld      r13, #BLOCK_RECORDS
load_record:
        ld      r1, r11
        call    read_record
        jr      nz, load_fail
        cp      r11, #recbuf
        jr      ne, load_next
        ld      r0, recbuf
        cp      r0, #XOUT_MAGIC
        jr      ne, load_fail
        ld      r0, recbuf+XOUT_NSEG
        cp      r0, #1
        jr      ne, load_fail
        ld      r0, r9                  ; the file holds the segment
        sll     r0, #7
        sub     r0, #XOUT_HEADER
        cp      r0, recbuf+XOUT_SG_LEN
        jr      ult, load_fail
        ld      r4, #SYS_BASE
        ld      r5, #recbuf+XOUT_HEADER
        ld      r0, #128-XOUT_HEADER
        ldirb   @r4, @r5, r0
        ld      r11, r4
        jr      load_count
load_next:
        add     r11, #128
load_count:
        dec     r9, #1
        ret     z
        incb    rl7, #1
        djnz    r13, load_record
        jr      load_block

;;; Reads track RL6 sector RL7 to R1. Z when it did.
read_record:
        outb    DISK_TRACK, rl6
        outb    DISK_SECTOR, rl7
        outb    DISK_DMAL, rl1
        outb    DISK_DMAH, rh1
        ldb     rl0, #CMD_READ
        outb    DISK_COMMAND, rl0
        inb     rl0, DISK_COMMAND
        testb   rl0
        ret

cpm_sys:
        byte    0, 'CPM     SYS'
        align   2
dirbuf: equ     $
recbuf: equ     dirbuf+128
