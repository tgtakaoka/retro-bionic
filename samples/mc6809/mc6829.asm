;;; The MC6829 MMUs on a board with `I MMU`: out of reset every address
;;; is page $3FF, so this runs from that page's FA00-FDFF and its
;;; vectors. It gives the MMUs their key values (data sheet example 1),
;;; maps task 0's $XXXX to $1FXXXX (example 2), then checks an EXTMEM
;;; page, enters task 5 by the operate key and the fuse, comes back by
;;; SWI, returns by the fuse and RTI, and prints PASS or FAIL.
        cpu     6809
        include "mc6809.inc"

;;; The I/O page is physical $1FFF00 with the MMUs: FF00 of page $3FF.
ACIA:   equ     $FF00
        include "../mc6800/mc6850.inc"

MMU:    equ     $FE00           ; task 0's register window
MMU0:   equ     MMU+$40         ; the first MMU's key value
SBIT:   equ     MMU+$48
FUSE:   equ     MMU+$49
ACCESS: equ     MMU+$4A
OPERAT: equ     MMU+$4B
USER:   equ     5               ; MMU1's second task
PHASE:  equ     $2000           ; in task 0's own memory
MARK:   equ     $0010           ; in the user's page 0

        org     VEC_SWI
        fdb     swi_handler
        org     VEC_RESET
        fdb     main

        org     $FA00
main:
        ;; Example 1: key values 7..1 to MMU7..MMU1.
        ldx     #MMU0+8
        lda     #7
kv_init:
        sta     ,-x
        deca
        bne     kv_init
        ;; Example 2: task 0's page n is $3E0+n; then MMU0 lets go.
        clr     ACCESS
        ldx     #MMU
        ldd     #$3E0
m0_init:
        std     ,x++
        incb
        bne     m0_init
        clr     MMU0
        lds     #$F800
        lda     #CDS_RESET_gc
        sta     ACIA_control
        lda     #WSB_8N1_gc
        sta     ACIA_control
        ldx     #banner
        bsr     puts
        ;; The key values read back; S is set.
        ldx     #MMU0
        clra
kv_check:
        ldb     ,x+
        andb    #7
        pshs    a
        cmpb    ,s+
        bne     fail
        inca
        cmpa    #8
        bne     kv_check
        lda     SBIT
        cmpa    #1
        bne     fail
        ;; Page $100, in EXTMEM, keeps its byte while page 0 maps away.
        ldd     #$100
        std     MMU
        lda     #$A5
        sta     $0000
        ldd     #$3E0
        std     MMU
        clr     $0000
        ldd     #$100
        std     MMU
        lda     $0000
        cmpa    #$A5
        bne     fail
        ;; Task 5: page 0 is $101, the others as task 0's.
        lda     #USER
        sta     ACCESS
        ldx     #MMU
        ldd     #$3E0
m5_init:
        std     ,x++
        incb
        bne     m5_init
        ldd     #$101
        std     MMU
        clr     ACCESS
        clr     PHASE
        ;; Change from task 0 to task 5: the fuse runs out as JMP ends.
        lda     #USER
        sta     OPERAT
        lda     #4
        sta     FUSE
        jmp     user

fail:
        ldx     #failed
        bsr     puts
halt:
        ldx     #VEC_SWI
        stx     VEC_SWI
        swi                     ; halt to system

puts:
        lda     ,x+
        beq     puts_end
        bsr     putchar
        bra     puts
puts_end:
        rts

putchar:
        ldb     ACIA_status
        bitb    #TDRE_bm
        beq     putchar
        sta     ACIA_data
        rts

;;; Task 5, its stack in its own page 0.
user:
        lds     #$0800
        lda     #$C3
        sta     MARK
        swi                     ; to task 0
        lda     MARK            ; back by RTI
        cmpa    #$C3
        bne     fail_user
        swi                     ; to task 0 again, to finish
fail_user:
        lbra    fail            ; page $3FF is task 5's FA00 too

;;; The vector fetch put the CPU in task 0 with S set.
swi_handler:
        lda     SBIT
        cmpa    #1
        bne     fail
        lda     OPERAT
        cmpa    #USER
        bne     fail
        lda     PHASE
        bne     finish
        inc     PHASE
        ;; The user's byte is in page $101: look at it through page 2.
        ldd     #$101
        std     MMU+4
        lda     $1000+MARK
        cmpa    #$C3
        bne     fail
        ldd     #$3E2
        std     MMU+4
        ;; The RTI's pulls come from task 5's stack.
        lda     #1
        sta     FUSE
        rti
finish:
        ldx     #passed
        lbsr    puts
        lbra    halt

banner: fcc     "MC6829 "
        fcb     0
passed: fcc     "PASS"
        fcb     $0D,$0A,0
failed: fcc     "FAIL"
        fcb     $0D,$0A,0
