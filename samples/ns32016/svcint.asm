;;; -*- mode: asm; mode: flyspell-prog; -*-
;;; System calls while a fast tick runs. SVC leaves PSR I set, so a tick
;;; may be taken between the trap and its handler's first instruction.
        include "ns32016.inc"
        include "../mc6800/mc6850.inc"

TICK_CONTROL:   equ     0xFFFC10
TICK_INTR:      equ     0xFFFC11
TICK_RATE:      equ     0xFFFC12

stack:  equ     0x4000
calls:  equ     20000

        include "vectors.inc"

        org     0x20
dispatch:
        .word   module, isr     ; NVI
        .word   module, isr_other ; NMI
        .word   module, isr_other ; ABT
        .word   module, isr_other ; SLAVE
        .word   module, isr_other ; ILL
        .word   module, isr_svc ; SVC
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
        movqd   0, @served
        movb    250, @TICK_RATE
        movqb   2, @TICK_INTR
        movqb   1, @TICK_CONTROL
        bispsrw PSR_I
        addr    @text_start, r1
        bsr     puts

        movd    calls, r6
        movqd   0, r5
loop:
        svc
        addqd   1, r5
        acbd    -1, r6, loop

        movqb   0, @TICK_CONTROL
        addr    @text_good, r1
        cmpd    r5, @served
        bne     wrong
        cmpd    calls, r5
        beq     report
wrong:
        addr    @text_wrong, r1
report:
        bsr     puts
        cmpqd   0, @ticks
        bne     finish
        addr    @text_none, r1
        bsr     puts
finish:
        bsr     queue_wait_empty
halt_to_system:
        bpt

;;; SVC returns to itself
isr_svc:
        addqd   1, @served
        addqd   1, 0(sp)
        rett    0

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

        include "io.inc"


text_start:     .byte   "system calls under a fast tick", 0
text_good:      .byte   " good", 0x0D, 0x0A, 0
text_wrong:     .byte   " WRONG", 0x0D, 0x0A, 0
text_none:      .byte   "no ticks", 0x0D, 0x0A, 0
text_trap:      .byte   "?trap", 0x0D, 0x0A, 0

vars:   equ     0x5000
ticks:  equ     vars+0
served: equ     vars+4
