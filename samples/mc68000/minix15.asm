;;; -*- mode: asm; mode: flyspell-prog; -*-
;;; Minix's bootstrap, as 2.11BSD's boot reads /unix: on the SD card
;;; beside minix15a.dsk, which L mounts as drive A, it reads /minix out of
;;; drive A's Minix file system and runs it. /minix is the image
;;; tools/build makes: its first sector holds, from offset 480, each
;;; program's sectors and its bss in sectors; the programs follow,
;;; kernel, mm, fs, init and menu, and run from 0 in that order with
;;; their bss zeroed. The kernel's vectors at 0 give its SSP and PC.
        include "mc68000.inc"
DISK:   equ     $FFFFE0
        include "../i8080/sector_disk.inc"

SECTOR:         equ     512
BLOCK:          equ     1024    ; a Minix block, two sectors
;;; The super block, in block 1.
S_IMAP_BLOCKS:  equ     4
S_ZMAP_BLOCKS:  equ     6
S_MAGIC:        equ     16
SUPER_MAGIC:    equ     $137F
;;; An inode; they number from 1, from block 2 after both maps.
INODE_SIZE:     equ     32
I_SIZE:         equ     4
I_ZONE:         equ     14      ; 7 direct zones, then the indirect one
DIRECT:         equ     7
ROOT_INODE:     equ     1
;;; A directory entry: its inode, then the name, NUL-padded.
DIR_SIZE:       equ     16
D_NAME:         equ     2
;;; The image's first sector.
BOOT_TABLE:     equ     480
PROGRAMS:       equ     5

;;; Below the first megabyte's top, clear of the image, which loads
;;; from 0.
LOADER:         equ     $F0000
stack:          equ     LOADER

        org     VEC_RESET
        dc.l    stack
        dc.l    boot

        org     LOADER+$4000
super:          ds.b    BLOCK
inodes:         ds.b    BLOCK
dir:            ds.b    BLOCK
indirect:       ds.b    BLOCK
first:          ds.b    SECTOR  ; the image's first sector
inode:          ds.b    INODE_SIZE ; the file being read
indirect_zone:  ds.w    1       ; the block indirect holds, 0 for none
inode_block:    ds.w    1       ; the first block of inodes

        org     LOADER
boot:
        move.b  #CDS_RESET_gc,(ACIA_control).w
        move.b  #WSB_8N1_gc,(ACIA_control).w
        lea     (booting,pc),a0
        bsr.w   puts
        lea     (no_drive,pc),a0
        btst    #0,(DISK_MOUNTED).w
        beq.w   fail
        clr.b   (DISK_DRIVE).w
        moveq   #1,d0
        lea     (super).l,a0
        bsr.w   read_block
        lea     (no_minix_fs,pc),a1
        cmpi.w  #SUPER_MAGIC,(S_MAGIC,a0)
        bne.w   fail_a1
        moveq   #2,d0
        add.w   (S_IMAP_BLOCKS,a0),d0
        add.w   (S_ZMAP_BLOCKS,a0),d0
        move.w  d0,(inode_block).l
        moveq   #ROOT_INODE,d0
        bsr.w   get_inode

;;; Find "minix" in the root directory.
        moveq   #0,d7           ; the entry's offset
search:
        lea     (no_image,pc),a1
        cmp.l   (inode+I_SIZE).l,d7
        bcc.w   fail_a1
        move.w  d7,d0
        and.w   #BLOCK-1,d0
        bne.s   search_entry
        move.l  d7,d0
        moveq   #10,d1
        lsr.l   d1,d0           ; the directory's block
        bsr.w   bmap
        lea     (dir).l,a0
        bsr.w   read_block
search_entry:
        move.w  d7,d0
        and.w   #BLOCK-1,d0
        lea     (dir).l,a0
        adda.w  d0,a0
        add.l   #DIR_SIZE,d7
        tst.w   (a0)
        beq.s   search
        lea     (D_NAME,a0),a1
        lea     (image_name,pc),a2
        moveq   #image_name_end-image_name-1,d0
compare:
        cmpm.b  (a1)+,(a2)+
        dbne    d0,compare
        bne.s   search
        move.w  (a0),d0
        bsr.w   get_inode

;;; Load its programs, from sector 1, to 0 on.
        moveq   #0,d0
        lea     (first).l,a0
        bsr.w   read_sector_of
        lea     (first+BOOT_TABLE).l,a2
        suba.l  a3,a3           ; where the next program goes
        moveq   #1,d7           ; the image's next sector
        moveq   #PROGRAMS-1,d6
program:
        move.w  (a2)+,d5        ; sectors
        bra.s   program_next
program_sector:
        move.l  d7,d0
        movea.l a3,a0
        bsr.w   read_sector_of
        addq.l  #1,d7
        adda.w  #SECTOR,a3
program_next:
        dbra    d5,program_sector
        moveq   #0,d5
        move.w  (a2)+,d5        ; bss sectors
        lsl.l   #7,d5           ; in longs
        bra.s   bss_next
bss_long:
        clr.l   (a3)+
bss_next:
        subq.l  #1,d5
        bcc.s   bss_long
        dbra    d6,program
        movea.l (VEC_RESET).w,sp
        movea.l (VEC_RESET+4).w,a0
        jmp     (a0)

;;; Read sector D0.L of the file to A0.
read_sector_of:
        move.l  a0,-(sp)
        move.l  d0,-(sp)
        lsr.l   #1,d0
        bsr.s   bmap
        add.l   d0,d0
        move.l  (sp)+,d1
        and.l   #1,d1
        add.l   d1,d0
        movea.l (sp)+,a0
        bra.w   read_sector

;;; D0.L=the zone holding block D0.L of the file.
bmap:
        lea     (inode+I_ZONE).l,a1
        cmp.l   #DIRECT,d0
        bcs.s   bmap_zone
        lea     (too_big,pc),a1
        sub.l   #DIRECT,d0
        cmp.l   #BLOCK/2,d0
        bcc.w   fail_a1
        move.l  d0,-(sp)
        move.w  (inode+I_ZONE+DIRECT*2).l,d0
        cmp.w   (indirect_zone).l,d0
        beq.s   bmap_indirect
        move.w  d0,(indirect_zone).l
        lea     (indirect).l,a0
        bsr.s   read_block
bmap_indirect:
        move.l  (sp)+,d0
        lea     (indirect).l,a1
bmap_zone:
        add.w   d0,d0
        moveq   #0,d1
        move.w  (a1,d0.w),d1
        lea     (hole,pc),a1
        beq.w   fail_a1
        move.l  d1,d0
        rts

;;; Copy inode D0.W to inode.
get_inode:
        subq.w  #1,d0
        move.w  d0,d1
        lsr.w   #5,d0
        add.w   (inode_block).l,d0
        lea     (inodes).l,a0
        bsr.s   read_block
        and.w   #BLOCK/INODE_SIZE-1,d1
        lsl.w   #5,d1
        adda.w  d1,a0
        lea     (inode).l,a1
        moveq   #INODE_SIZE/4-1,d0
get_inode_copy:
        move.l  (a0)+,(a1)+
        dbra    d0,get_inode_copy
        clr.w   (indirect_zone).l
        rts

;;; Read block D0.W to A0, which it keeps.
read_block:
        move.l  a0,-(sp)
        and.l   #$FFFF,d0
        add.l   d0,d0
        bsr.s   read_sector
        addq.l  #1,d0
        lea     (SECTOR,a0),a0
        bsr.s   read_sector
        movea.l (sp)+,a0
        rts

;;; Read sector D0.L to A0, both kept.
read_sector:
        move.l  d0,-(sp)
        move.b  d0,(DISK_SECTOR).w
        lsr.w   #8,d0
        move.b  d0,(DISK_TRACK).w
        move.l  a0,d0
        move.b  d0,(DISK_DMAL).w
        lsr.l   #8,d0
        move.b  d0,(DISK_DMAH).w
        lsr.l   #8,d0
        move.b  d0,(DISK_DMAX).w
        move.b  #CMD_READ,(DISK_COMMAND).w
        move.l  (sp)+,d0
        lea     (read_error,pc),a1
        tst.b   (DISK_COMMAND).w
        bne.s   fail_a1
        rts

fail_a1:
        movea.l a1,a0
fail:
        bsr.s   puts
        illegal                 ; halt to system

puts:
        move.b  (a0)+,d0
        beq.s   puts_end
puts_wait:
        btst    #1,(ACIA_status).w ; TDRE_bm
        beq.s   puts_wait
        move.b  d0,(ACIA_data).w
        bra.s   puts
puts_end:
        rts

        align   2
booting:        dc.b    'Booting /minix', $0D, $0A, 0
        align   2
no_drive:       dc.b    'no drive A', $0D, $0A, 0
        align   2
no_minix_fs:    dc.b    'no Minix file system on A', $0D, $0A, 0
        align   2
no_image:       dc.b    'no /minix', $0D, $0A, 0
        align   2
too_big:        dc.b    '/minix too big', $0D, $0A, 0
        align   2
hole:           dc.b    'hole in /minix', $0D, $0A, 0
        align   2
read_error:     dc.b    'read error', $0D, $0A, 0
        align   2
image_name:     dc.b    'minix', 0
image_name_end:
