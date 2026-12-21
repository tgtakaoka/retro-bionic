;;; -*- mode: asm; mode: flyspell-prog; -*-
;;; A store, a pointer loaded and 8(pointer) read make the bus cycles of a
;;; trap entry when the pointer is below 64 KB: the debugger must not take
;;; them for one, not even with the pointer there twice, as a handlers'
;;; module is. The BPT at the end has a module of its own, and must stop.
        include "ns32016.inc"
        include "../mc6800/mc6850.inc"

stack:  equ     0x4000
node1:  equ     0x5000
node2:  equ     0x6000
far:    equ     0x16000         ; its low word is node2's
store:  equ     0x7000

        include "vectors.inc"

        org     0x20
dispatch:
        .word   module, isr_nvi ; NVI
        .word   module, isr_other ; NMI
        .word   module, isr_other ; ABT
        .word   module, isr_other ; SLAVE
        .word   module, isr_other ; ILL
        .word   module, isr_svc ; SVC
        .word   module, isr_other ; DVZ
        .word   module, isr_other ; FLG
        .word   module_bpt, isr_bpt ; BPT
        .word   module, isr_other ; TRC
        .word   module, isr_other ; UND

module_bpt:
        .double 0, 0, 0, 0

        org     0x100
init:
        lprw    mod, module
        lprd    sp, stack
        lprd    intbase, dispatch
        bsr     init_io
        bispsrw PSR_I
        movd    0x01234567, @node2+8
        movd    0x89ABCDEF, @far+8

        addr    @text_far, r1
        movd    far, r2
        movd    0x89ABCDEF, r5
        bsr     run
        addr    @text_user, r1
        bsr     puts
        bsr     queue_wait_empty
        movd    node2, @node1
        bispsrw PSR_S
        lprd    sp, stack-0x800
        bicpsrw PSR_S
        movw    PSR_U|PSR_S|PSR_I, tos
        movw    module, tos
        addr    @user, tos
        rett    0
user:
        addr    @node1, r0
        addr    @store, r2
        movd    1000, r6
        movqd   0, r4
user_loop:
        movd    r6, 0(r2)
        movd    0(r0), r1
        movd    8(r1), r3
        addd    r3, r4
        acbd    -1, r6, user_loop
        svc
isr_svc:
        adjspb  -8
        bispsrw PSR_I
        movd    0x01234567, r5
        bsr     report
        addr    @text_near, r1
        movd    node2, r2
        movd    0x01234567, r5
        bsr     run
        addr    @text_done, r1
        bsr     puts
        bsr     queue_wait_empty
halt_to_system:
        bpt

;;; @param R1 name
;;; @param R2 pointer
;;; @param R5 what is at 8(R2)
run:
        movd    r2, @node1
        movd    r2, @node1+4
        bsr     puts
        bsr     queue_wait_empty
        addr    @node1, r0
        addr    @store, r2
        movd    1000, r6
        movqd   0, r4
run_loop:
        movd    r6, 0(r2)
        movd    0(r0), r1
        movd    8(r1), r3
        addd    r3, r4
        acbd    -1, r6, run_loop
;;; R4 is to be 1000 times R5
report:
        muld    1000, r5
        addr    @text_good, r1
        cmpd    r4, r5
        beq     puts
        addr    @text_wrong, r1
        br      puts

isr_bpt:
        addr    @text_bpt, r1
        bsr     puts
        bsr     queue_wait_empty
isr_bpt_loop:
        br      isr_bpt_loop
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

text_far:       .byte   "pointer above 64 KB", 0
text_user:      .byte   "below, user mode", 0
text_near:      .byte   "below, supervisor mode", 0
text_good:      .byte   " good", 0x0D, 0x0A, 0
text_wrong:     .byte   " WRONG", 0x0D, 0x0A, 0
text_done:      .byte   "done", 0x0D, 0x0A, 0
text_bpt:       .byte   "?BPT did not stop", 0x0D, 0x0A, 0
text_trap:      .byte   "?trap", 0x0D, 0x0A, 0
