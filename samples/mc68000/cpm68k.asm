;;; -*- mode: asm; mode: flyspell-prog; -*-
;;; CP/M-68K 1.3 cold boot, as DRI's CPMLDR boots: U uploads this and O
;;; mounts cpm68ka.dsk as A:. It finds CPM.SYS, user 0, in A:'s
;;; directory, an absolute command file holding CCP, BDOS and the BIOS,
;;; loads its text and data at the text's address, zeroes its BSS and
;;; enters it there with SSP at the BIOS. A: is an hd8 disk. cpm68k10.s19
;;; is a copy, for cpm68k10a.dsk's MC68010 system.
        include "mc68000.inc"
        include "cpm68k.inc"
DISK:   equ     $FFFFE0
        include "../i8080/sector_disk.inc"

FORMAT_HD8:     equ     1       ; the format DRIVE reads back
;;; hd8: 256 sectors of 128 bytes a track, from 0, after two system
;;; tracks; 8K blocks, the first four the directory of 1024 entries.
SECTOR:         equ     128
OFF:            equ     2
BLOCK_RECORDS:  equ     8192/SECTOR
DIR_RECORDS:    equ     4*BLOCK_RECORDS
EXM:            equ     3       ; an entry spans 4 logical extents
;;; A directory entry.
ENTRY_SIZE:     equ     32
E_EX:           equ     12
E_S2:           equ     14
E_RC:           equ     15
E_BLOCKS:       equ     16      ; 16-bit block numbers, low byte first
;;; The command file's header.
H_MAGIC:        equ     0       ; 601AH: contiguous
H_TEXT:         equ     2
H_DATA:         equ     6
H_BSS:          equ     10
H_START:        equ     22
HEADER_SIZE:    equ     28

        org     VEC_RESET
        dc.l    boot            ; SSP
        dc.l    boot

        org     CPM-$800
buffer:         ds.b    SECTOR
records:        ds.w    1       ; CPM.SYS's records

        org     CPM-$700
boot:
        move.b  #CDS_RESET_gc,(ACIA_control).w
        move.b  #WSB_8N1_gc,(ACIA_control).w
        lea     (no_drive,pc),a1
        btst    #0,(DISK_MOUNTED).w
        beq.w   fail
        clr.b   (DISK_DRIVE).w
        move.b  (DISK_DRIVE).w,d0
        lsr.b   #4,d0
        cmp.b   #FORMAT_HD8,d0
        bne.w   fail

;;; Find user 0's CPM.SYS, the entry of its first 64K.
        moveq   #0,d6           ; directory record
search:
        lea     (no_system,pc),a1
        cmp.w   #DIR_RECORDS,d6
        beq.w   fail
        move.w  d6,d0
        lea     (buffer).l,a0
        bsr.w   read_record
        addq.w  #1,d6
        moveq   #SECTOR/ENTRY_SIZE-1,d5
search_entry:
        lea     (system_name,pc),a2
        movea.l a0,a3
        moveq   #12-1,d0        ; user, name and type
compare:
        move.b  (a3)+,d1
        and.b   #$7F,d1         ; attribute bits
        cmp.b   (a2)+,d1
        dbne    d0,compare
        bne.s   search_next
        move.b  (E_EX,a0),d0
        and.b   #$FF-EXM,d0
        or.b    (E_S2,a0),d0
        beq.s   found
search_next:
        lea     (ENTRY_SIZE,a0),a0
        dbra    d5,search_entry
        bra.s   search

;;; Its records: the last logical extent's 128 each, and RC.
found:
        moveq   #EXM,d0
        and.b   (E_EX,a0),d0
        lsl.w   #7,d0
        moveq   #0,d1
        move.b  (E_RC,a0),d1
        add.w   d1,d0
        move.w  d0,(records).l
        lea     (E_BLOCKS,a0),a4 ; its blocks, kept in the buffer
        lea     (entry,pc),a0
        moveq   #16/2-1,d0
copy_blocks:
        move.w  (a4)+,(a0)+
        dbra    d0,copy_blocks

;;; The header: the text, after it, goes to its address.
        moveq   #0,d6           ; the file's record
        lea     (buffer).l,a0
        bsr.s   read_file
        lea     (not_command,pc),a1
        cmpi.w  #$601A,(H_MAGIC,a0)
        bne.w   fail
        movea.l (H_START,a0),a5
        move.l  (H_TEXT,a0),d4
        add.l   (H_DATA,a0),d4  ; bytes to load
        move.l  (H_BSS,a0),d3
        lea     (-HEADER_SIZE,a5),a0
        moveq   #0,d6
load:
        bsr.s   read_file
        lea     (SECTOR,a0),a0
        addq.w  #1,d6
        cmp.w   (records).l,d6
        bne.s   load
        lea     (a5,d4.l),a0    ; BSS
        bra.s   bss_next
bss_byte:
        clr.b   (a0)+
bss_next:
        subq.l  #1,d3
        bcc.s   bss_byte
        movea.l #BIOS,sp
        jmp     (a5)

;;; Read the file's record D6.W to A0.
read_file:
        lea     (too_big,pc),a1
        cmp.w   (records).l,d6
        bcc.s   fail
        move.w  d6,d0
        lsr.w   #6,d0           ; BLOCK_RECORDS
        add.w   d0,d0
        lea     (entry,pc),a2
        move.b  (1,a2,d0.w),d1  ; the block, high byte
        lsl.w   #8,d1
        move.b  (a2,d0.w),d1
        lsl.w   #6,d1
        move.w  d6,d0
        and.w   #BLOCK_RECORDS-1,d0
        add.w   d1,d0
;;; Read data record D0.W to A0.
read_record:
        move.b  d0,(DISK_SECTOR).w
        lsr.w   #8,d0
        addq.b  #OFF,d0
        move.b  d0,(DISK_TRACK).w
        move.l  a0,d0
        move.b  d0,(DISK_DMAL).w
        lsr.l   #8,d0
        move.b  d0,(DISK_DMAH).w
        lsr.l   #8,d0
        move.b  d0,(DISK_DMAX).w
        move.b  #CMD_READ,(DISK_COMMAND).w
        lea     (read_error,pc),a1
        tst.b   (DISK_COMMAND).w
        bne.s   fail
        rts

fail:
        move.b  (a1)+,d0
        beq.s   halt
fail_wait:
        btst    #1,(ACIA_status).w ; TDRE_bm
        beq.s   fail_wait
        move.b  d0,(ACIA_data).w
        bra.s   fail
halt:
        illegal                 ; halt to system

entry:          ds.b    16      ; CPM.SYS's block numbers
system_name:    dc.b    0, 'CPM     SYS'
        align   2
no_drive:       dc.b    'no hd8 drive A', $0D, $0A, 0
        align   2
no_system:      dc.b    'no CPM.SYS on A', $0D, $0A, 0
        align   2
not_command:    dc.b    'CPM.SYS not a command file', $0D, $0A, 0
        align   2
too_big:        dc.b    'CPM.SYS over 64K', $0D, $0A, 0
        align   2
read_error:     dc.b    'read error', $0D, $0A, 0
