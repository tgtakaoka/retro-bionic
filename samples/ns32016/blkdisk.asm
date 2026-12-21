;;; -*- mode: asm; mode: flyspell-prog; -*-
;;; The block disk and the tick timer, with NetBSD's access widths and the
;;; MMU off. Reads block 0 of bd0, and
;;; writes, reads back and restores blocks of bd1, while the tick and the
;;; console share the interrupt line.
        include "ns32016.inc"
        include "../mc6800/mc6850.inc"

TICK_CONTROL:   equ     0xFFFC10
TICK_INTR:      equ     0xFFFC11
TICK_RATE:      equ     0xFFFC12
DISK_UNIT:      equ     0xFFFC20
DISK_COMMAND:   equ     0xFFFC21
DISK_COUNT:     equ     0xFFFC22
DISK_MOUNTED:   equ     0xFFFC23
DISK_BLOCK:     equ     0xFFFC24
DISK_DMA:       equ     0xFFFC28
DISK_SIZE:      equ     0xFFFC2C
CMD_READ:       equ     1
CMD_WRITE:      equ     2

stack:  equ     0x4000
saved:  equ     0x10000         ; what bd1 held
out:    equ     0x20200         ; what goes there
in:     equ     0x31E00         ; and comes back, across a 64 KB boundary
blocks: equ     8
bytes:  equ     blocks*512
at:     equ     0x1234          ; two bytes of the block number count
rate:   equ     250

        include "vectors.inc"

        org     0x20
dispatch:
        .word   module, isr     ; NVI
        .word   module, isr_other ; NMI
        .word   module, isr_other ; ABT
        .word   module, isr_other ; SLAVE
        .word   module, isr_other ; ILL
        .word   module, isr_other ; SVC
        .word   module, isr_other ; DVZ
        .word   module, isr_other ; FLG
        .word   module, halt_to_system ; BPT
        .word   module, isr_other ; TRC
        .word   module, isr_other ; UND

        org     0x100
init:
        lprw    mod, module
        lprd    sp, stack
        lprd    intbase, dispatch
        bsr     init_io
        movqd   0, @ticks
        movqd   0, @failed
        movb    rate, @TICK_RATE
        movqb   2, @TICK_INTR
        movqb   1, @TICK_CONTROL
        bispsrw PSR_I

        addr    @text_mounted, r1
        bsr     puts
        movzbd  @DISK_MOUNTED, r1
        bsr     print_hex
        movqb   0, @DISK_UNIT
        addr    @text_size, r1
        bsr     puts
        movd    @DISK_SIZE, r1
        bsr     print_hex
        movqb   1, @DISK_UNIT
        bsr     putspace
        movd    @DISK_SIZE, r1
        bsr     print_hex
        movd    @DISK_SIZE, @size
        bsr     newline

        movd    0xC01A, r4      ; the registers read back
        movd    r4, @DISK_BLOCK
        movd    0x123456, @DISK_DMA
        movb    0x5A, @DISK_COUNT
        movd    @DISK_BLOCK, r0
        movd    r4, r1
        addr    @text_regs, r2
        bsr     check
        movd    @DISK_DMA, r0
        movd    0x123456, r1
        bsr     check
        movzbd  @DISK_COUNT, r0
        movd    0x5A, r1
        bsr     check
        movzbd  @DISK_UNIT, r0
        movqd   1, r1
        bsr     check

        movqd   0, r3           ; bd0's first block
        movqd   0, r4
        movd    saved, r5
        movqd   1, r6
        movd    CMD_READ, r7
        addr    @text_read0, r2
        bsr     disk_io

        movqd   1, r3           ; keep bd1's
        movd    at, r4
        movd    saved, r5
        movd    blocks, r6
        movd    CMD_READ, r7
        addr    @text_save, r2
        bsr     disk_io

        movd    out, r1         ; a pattern
        movd    bytes/4, r0
        movd    0x89ABCDEF, r2
fill:
        movd    r2, 0(r1)
        addd    0x1F3D5B79, r2
        addqd   4, r1
        acbd    -1, r0, fill
        movd    out, r5
        movd    CMD_WRITE, r7
        addr    @text_write, r2
        bsr     disk_io
        movd    in, r5
        movd    CMD_READ, r7
        addr    @text_back, r2
        bsr     disk_io
        movd    out, r1
        bsr     compare
        addqd   3, r4           ; one from the middle
        movqd   1, r6
        bsr     disk_io
        movd    out+3*512, r1
        bsr     compare

        movd    at, r4          ; as it was
        movd    blocks, r6
        movd    saved, r5
        movd    CMD_WRITE, r7
        addr    @text_restore, r2
        bsr     disk_io
        movd    in, r5
        movd    CMD_READ, r7
        bsr     disk_io
        movd    saved, r1
        bsr     compare

;;; What must fail
        movd    @size, r4
        addr    @text_past, r2
        bsr     disk_fail
        addd    -blocks+1, r4   ; only its last block is past the end
        bsr     disk_fail
        movqd   0, r4
        movd    0xFFE200, r5    ; into the devices' page
        addr    @text_dma, r2
        bsr     disk_fail
        movd    in, r5
        movqd   3, r3
        addr    @text_unit, r2
        bsr     disk_fail

;;; Tick and console together
        movd    @ticks, @before
        movd    200, r7
busy:
        addr    @text_busy, r1
        bsr     puts
        acbd    -1, r7, busy
        bsr     newline
        movd    @ticks, r1
        subd    @before, r1
        bsr     print_hex
        addr    @text_ticks, r1
        bsr     puts
        movd    @failed, r1
        bsr     print_hex
        addr    @text_failed, r1
        bsr     puts
        bsr     queue_wait_empty
        movqb   0, @TICK_CONTROL
halt_to_system:
        bpt

;;; The kernel's bd_io()
;;; @param R3 unit
;;; @param R4 block
;;; @param R5 address
;;; @param R6 blocks
;;; @param R7 command
;;; @return R0 status
bd_io:
        bicpsrw PSR_I
        movb    r3, @DISK_UNIT
        movb    r6, @DISK_COUNT
        movd    r4, @DISK_BLOCK
        movd    r5, @DISK_DMA
        movb    r7, @DISK_COMMAND
        movzbd  @DISK_COMMAND, r0
        bispsrw PSR_I
        ret     0
;;; @param R2 its name
disk_io:
        bsr     bd_io
        movqd   0, r1
        br      check
disk_fail:
        movd    CMD_READ, r7
        bsr     bd_io
        movqd   1, r1
;;; @param R0 value
;;; @param R1 what it should be
;;; @param R2 name
check:
        save    [r0,r1]
        cmpd    r0, r1
        beq     check_good
        addqd   1, @failed
        movd    r2, r1
        bsr     puts
        bsr     putspace
        movd    4(sp), r1
        bsr     print_hex
        bsr     putspace
        movd    0(sp), r1
        bsr     print_hex
        addr    @text_wrong, r1
        bsr     puts
check_good:
        restore [r0,r1]
        ret     0
;;; R6 blocks at R5 with those at R1
compare:
        save    [r0,r1,r2]
        movd    r2, @name
        movd    r6, r0
        lshd    7, r0
        movd    r5, r2
        cmpsd   []
        beq     compare_good    ; Z: equal to the end
        movd    @name, r2
        movqd   1, r1
        movqd   0, r0
        bsr     check
compare_good:
        restore [r0,r1,r2]
        ret     0

;;; The tick first, then the console: both may ask at once
isr:
        save    [r0]
        tbitb   7, @TICK_CONTROL ; reading acknowledges
        bfc     isr_console
        addqd   1, @ticks
isr_console:
        restore [r0]
        br      isr_nvi
isr_other:
        addr    @text_trap, r1
        bsr     puts
        bpt

;;; Print string
;;; @param R1 string
;;; @clobber R0 R1
puts:
        movzbd  0(r1), r0
        cmpqb   0, r0
        beq     puts_exit
        bsr     putchar
        addqd   1, r1
        br      puts
puts_exit:
        ret     0
;;; @param R1 value
;;; @clobber R0
print_hex:
        save    [r2]
        movd    8, r2
print_digit:
        rotd    4, r1
        movb    r1, r0
        andb    0x0F, r0
        addb    '0', r0
        cmpb    r0, '9'
        ble     print_put
        addb    'A'-'9'-1, r0
print_put:
        bsr     putchar
        acbd    -1, r2, print_digit
        restore [r2]
        ret     0

        include "io.inc"

text_mounted:   .byte   "mounted ", 0
text_size:      .byte   " blocks ", 0
text_regs:      .byte   "registers", 0
text_read0:     .byte   "read bd0", 0
text_save:      .byte   "read bd1", 0
text_write:     .byte   "write", 0
text_back:      .byte   "read back", 0
text_restore:   .byte   "restore", 0
text_past:      .byte   "past the end", 0
text_dma:       .byte   "bad address", 0
text_unit:      .byte   "no unit", 0
text_busy:      .byte   "tick and console ", 0
text_ticks:     .byte   " ticks, ", 0
text_failed:    .byte   " failed", 0x0D, 0x0A, 0
text_wrong:     .byte   " WRONG", 0x0D, 0x0A, 0
text_trap:      .byte   "?trap", 0x0D, 0x0A, 0

vars:   equ     0x5000
ticks:  equ     vars+0
failed: equ     vars+4
before: equ     vars+8
size:   equ     vars+12
name:   equ     vars+16
