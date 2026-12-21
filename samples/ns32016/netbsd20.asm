;;; -*- mode: asm; mode: flyspell-prog; -*-
;;; The bootstrap of NetBSD 2.0: loads /netbsd, an a.out kernel, off the
;;; root file system on bd0 and starts it. On the SD card beside
;;; netbsd20d0.dsk and netbsd20d1.dsk, loading it mounts them as bd0 and
;;; bd1. NetBSD needs the board's MMU: `I MMU`, then R, before G.
        include "ns32016.inc"
        include "../mc6800/mc6850.inc"

DISK_UNIT:      equ     0xFFFC20
DISK_COMMAND:   equ     0xFFFC21
DISK_COUNT:     equ     0xFFFC22
DISK_MOUNTED:   equ     0xFFFC23
DISK_BLOCK:     equ     0xFFFC24
DISK_DMA:       equ     0xFFFC28
CMD_READ:       equ     1

;;; Reads MMU_ID_gc whatever was written there, with the MMU on
MMU_ID:         equ     0xFFFC5C
MMU_ID_gc:      equ     0x532

;;; FFS, the fields of its superblock
SBLOCK:         equ     16      ; in 512-byte blocks
fs_iblkno:      equ     16      ; inodes in a cylinder group, in fragments
fs_bsize:       equ     48
fs_frag:        equ     56      ; fragments in a block
fs_fsbtodb:     equ     100     ; shift from fragments to 512-byte blocks
fs_nindir:      equ     116     ; block numbers in an indirect block
fs_inopb:       equ     120     ; inodes in a block
fs_ipg:         equ     184     ; inodes in a cylinder group
fs_fpg:         equ     188     ; fragments in a cylinder group
fs_magic:       equ     1372
FS_UFS1_MAGIC:  equ     0x011954
ROOTINO:        equ     2
;;; an inode
di_size:        equ     8
di_db:          equ     40
di_ib:          equ     88
NDADDR:         equ     12
DINODE_SHIFT:   equ     7       ; 128 bytes
;;; a directory entry
d_ino:          equ     0
d_reclen:       equ     4
d_namlen:       equ     7
d_name:         equ     8

;;; a.out, NetBSD/ns32k, demand paged: the header is part of the text
AOUT_MAGIC:     equ     0x0B018900
a_text:         equ     4
a_data:         equ     8
a_bss:          equ     12
a_syms:         equ     16
a_entry:        equ     20
KERNEL:         equ     0x2000  ; where the text starts
BOOT_MAGIC:     equ     0xC1E86394 ; boot parameters in R4, R6 and R7

;;; Above the kernel, its bss and its symbols
stack:          equ     0x300000
super:          equ     0x300000
inodes:         equ     0x310000
indirect:       equ     0x320000
directory:      equ     0x330000
image:          equ     0x400000 ; /netbsd as it is on the disk

        include "vectors.inc"

        org     0x20
dispatch:
        .word   module, trapped ; NVI
        .word   module, trapped ; NMI
        .word   module, trapped ; ABT
        .word   module, trapped ; SLAVE
        .word   module, trapped ; ILL
        .word   module, trapped ; SVC
        .word   module, trapped ; DVZ
        .word   module, trapped ; FLG
        .word   module, trapped ; BPT
        .word   module, trapped ; TRC
        .word   module, trapped ; UND

        org     0x80
init:
        lprw    mod, module
        lprd    sp, stack
        lprd    intbase, dispatch
        movb    CDS_RESET_gc, @ACIA_control
        movb    WSB_8N1_gc, @ACIA_control
        addr    @text_hello, r1
        bsr     puts

        movqd   0, @MMU_ID
        addr    @text_no_mmu, r1
        cmpd    @MMU_ID, MMU_ID_gc
        bne     failed
        addr    @text_no_disk, r1
        tbitb   0, @DISK_MOUNTED
        bfc     failed

        movqb   0, @DISK_UNIT
        movd    SBLOCK, r0
        movd    super, r1
        movd    16, r2
        bsr     read_blocks
        addr    @text_no_fs, r1
        cmpd    @super+fs_magic, FS_UFS1_MAGIC
        bne     failed

        movd    ROOTINO, r0
        bsr     read_inode
        bsr     find_kernel
        addr    @text_no_kernel, r1
        cmpqd   0, r0
        beq     failed
        bsr     read_inode

        movd    @inode, r4
        movd    di_size(r4), r4
        movqd   0, r3
        movd    image, r1
load:
        bsr     read_file
        addqd   1, r3
        addd    @super+fs_bsize, r1
        subd    @super+fs_bsize, r4
        cmpqd   0, r4
        blt     load

;;; The text with its header and the data, then the symbols after the bss
;;; as the kernel takes them: their size, them, the names
        addr    @text_no_aout, r1
        cmpd    @image, AOUT_MAGIC
        bne     failed
        movd    @image+a_text, r0
        addd    @image+a_data, r0
        movd    image, r1
        movd    KERNEL, r2
        movsb   []              ; leaves R1 and R2 after the data
        addd    @image+a_bss, r2
        movd    @image+a_syms, r0
        movd    r0, 0(r2)
        addqd   4, r2
        addd    r1, r0
        addd    0(r0), r0       ; with the names, their size first
        subd    r1, r0
        movsb   []
        addqd   3, r2
        bicb    3, r2
        movd    r2, r4          ; the end of the symbols
        movd    BOOT_MAGIC, r3
        movqd   0, r6           ; the boot device, bd0
        movqd   0, r7           ; and no boot flags
        movd    @image+a_entry, r0
        jump    0(r0)

failed:
        bsr     puts
trapped:
        bpt

;;; The root directory's entry for the kernel
;;; @return R0 its inode number, 0 if there is none
find_kernel:
        movd    @inode, r5
        movd    di_size(r5), r5 ; bytes left
        movqd   0, r3
find_block:
        movd    directory, r1
        bsr     read_file
        movd    directory, r6
find_entry:
        movd    d_ino(r6), r0
        cmpqd   0, r0
        beq     find_next
        cmpb    d_namlen(r6), kernel_name_len
        bne     find_next
        cmpd    d_name(r6), @kernel_name
        bne     find_next
        cmpw    d_name+4(r6), @kernel_name+4
        beq     find_exit
find_next:
        movzwd  d_reclen(r6), r0
        addd    r0, r6
        subd    r0, r5
        cmpqd   0, r5
        bge     find_none       ; none left
        movd    directory, r0
        addd    @super+fs_bsize, r0
        cmpd    r6, r0
        blo     find_entry
        addqd   1, r3
        br      find_block
find_none:
        movqd   0, r0
find_exit:
        ret     0

;;; Read an inode; |inode| is its address, and no indirect block is known
;;; @param R0 inode number
;;; @clobber R0 R1 R2 R3 R4
read_inode:
        movd    r0, r3
        quod    @super+fs_ipg, r0 ; cylinder group
        movd    r0, r4
        muld    @super+fs_ipg, r4
        subd    r4, r3          ; inode in the group
        muld    @super+fs_fpg, r0
        addd    @super+fs_iblkno, r0
        movd    r3, r4
        quod    @super+fs_inopb, r4 ; block of inodes
        movd    r4, r2
        muld    @super+fs_inopb, r2
        subd    r2, r3          ; inode in the block
        muld    @super+fs_frag, r4
        addd    r4, r0
        movd    inodes, r1
        bsr     read_fragments
        ashd    DINODE_SHIFT, r3
        addd    inodes, r3
        movd    r3, @inode
        movqd   0, @indirect_known
        ret     0

;;; Read a block of the file |inode|
;;; @param R3 block in the file
;;; @param R1 where to
;;; @clobber R0 R2
read_file:
        save    [r3,r4]
        movd    @inode, r4
        cmpd    r3, NDADDR
        bhs     read_indirect
        movd    di_db(r4)[r3:d], r0
        br      read_found
read_indirect:
        cmpqd   0, @indirect_known
        bne     indirect_ready
        save    [r1]
        movd    di_ib(r4), r0
        movd    indirect, r1
        bsr     read_fragments
        restore [r1]
        movqd   1, @indirect_known
indirect_ready:
        addd    -NDADDR, r3
        addr    @text_too_big, r0
        cmpd    r3, @super+fs_nindir
        bhs     fatal
        movd    @indirect[r3:d], r0
read_found:
        bsr     read_fragments
        restore [r3,r4]
        ret     0

;;; Read a block of the file system
;;; @param R0 fragment
;;; @param R1 where to
;;; @clobber R0 R2
read_fragments:
        movd    @super+fs_bsize, r2
        lshd    -9, r2
        lshd    @super+fs_fsbtodb, r0
;;; @param R0 512-byte block
;;; @param R1 where to
;;; @param R2 how many
read_blocks:
        movb    r2, @DISK_COUNT
        movd    r0, @DISK_BLOCK
        movd    r1, @DISK_DMA
        movb    CMD_READ, @DISK_COMMAND
        addr    @text_error, r0
        cmpqb   0, @DISK_COMMAND
        bne     fatal
        ret     0

;;; @param R0 why
fatal:
        movd    r0, r1
        br      failed

;;; Print string
;;; @param R1 string
;;; @clobber R0 R1
puts:
        movb    0(r1), r0
        cmpqb   0, r0
        beq     puts_exit
puts_wait:
        tbitb   1, @ACIA_status ; TDRE
        bfc     puts_wait
        movb    r0, @ACIA_data
        addqd   1, r1
        br      puts
puts_exit:
        tbitb   1, @ACIA_status ; NetBSD resets the ACIA
        bfc     puts_exit
        ret     0

text_hello:     .byte   0x0D, 0x0A, "NetBSD 2.0 bootstrap", 0x0D, 0x0A, 0
text_no_mmu:    .byte   "No MMU: type I MMU, then R and G", 0x0D, 0x0A, 0
text_no_disk:   .byte   "No disk on bd0", 0x0D, 0x0A, 0
text_no_fs:     .byte   "No file system on bd0", 0x0D, 0x0A, 0
text_no_kernel: .byte   "No /netbsd", 0x0D, 0x0A, 0
text_no_aout:   .byte   "/netbsd: not a kernel", 0x0D, 0x0A, 0
text_too_big:   .byte   "/netbsd: too big", 0x0D, 0x0A, 0
text_error:     .byte   "Disk error", 0x0D, 0x0A, 0

        align   4
kernel_name:    .byte   "netbsd"
kernel_name_end:
kernel_name_len: equ    kernel_name_end-kernel_name

vars:           equ     0x1000
inode:          equ     vars+0
indirect_known: equ     vars+4
