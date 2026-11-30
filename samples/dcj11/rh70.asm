;;; -*- mode: asm; mode: flyspell-prog; -*-
        include "../pdp11/pdp11.inc"
;;; The DCJ11 only: the disk is its board's.
        cpu     j11

;;; DL11 Asynchronous Line Interface
DL11    =       177560
DL11_VEC =      60
        include "../pdp11/dl11.inc"

;;; RH70 Massbus Controller
RH70    =       176700
RH70_VEC =      254
        include "rh70.inc"

        org     VEC_BPT
        .word   VEC_BPT, PSW_PRI7 ; for halt to system

        org     VEC_PWRFAIL
        .word   initialize, PSW_PRI7

        org     RH70_VEC
        .word   isr_rh70, PSW_PRI7

        org     ORG_RESET
        jmp     @#initialize

;;; Drive 0's last block: cylinder 814., track 18., sector 21.
last_cylinder   =       814.
last_block      =       18.*256.+21.
sector_words    =       256.

        org     4000
saved:  .blkw   sector_words    ; the block as it was
pattern:
        .blkw   sector_words    ; what is written
readback:
        .blkw   sector_words    ; what is read back

        org     1000
stack   =       .
initialize:
        mov     #stack, sp
        clr     interrupts
        clr     @#RH70_CS2      ; drive 0
        bit     #DS_MOL_bm, @#RH70_DS
        bne     ready
        mov     #msg_nodisk, r1
        br      report
ready:
        mov     #CS1_PRESET|CS1_GO_bm, @#RH70_CS1 ; volume valid
        ;; Keep the block, by polling
        mov     #saved, r1
        mov     #CS1_READ|CS1_GO_bm, r2
        jsr     pc, transfer
        bmi     error
        ;; Write a pattern, by an interrupt
        mov     #pattern, r1
        mov     #sector_words, r0
fill:   mov     r0, (r1)+
        swab    -2(r1)
        add     r0, -2(r1)
        dec     r0
        bne     fill
        mtps    #PSW_PRI0       ; Enable interrupt
        mov     #pattern, r1
        mov     #CS1_IE_bm|CS1_WRITE|CS1_GO_bm, r2
        jsr     pc, transfer
        bmi     error
        ;; Read it back, by an interrupt
        mov     #readback, r1
        mov     #CS1_IE_bm|CS1_READ|CS1_GO_bm, r2
        jsr     pc, transfer
        bmi     error
        ;; A search ends with the drive's attention, which interrupts;
        ;; writing its bit to AS clears it
        clr     done
        mov     #last_cylinder, @#RH70_DC
        mov     #last_block, @#RH70_DA
        mov     #CS1_IE_bm|CS1_SEARCH|CS1_GO_bm, @#RH70_CS1
search_wait:
        tst     done
        beq     search_wait
        mtps    #PSW_PRI7       ; Disable interrupt
        cmp     @#RH70_AS, #1
        bne     error
        mov     #1, @#RH70_AS
        tst     @#RH70_AS
        bne     error
        ;; A byte write changes its half of a register
        mov     #001234, @#RH70_BA
        movb    #056, @#RH70_BA+1
        cmp     @#RH70_BA, #027234
        bne     error
        movb    #176, @#RH70_BA
        cmp     @#RH70_BA, #027176
        bne     error
        ;; Put the block back, by polling
        mov     #saved, r1
        mov     #CS1_WRITE|CS1_GO_bm, r2
        jsr     pc, transfer
        bmi     error
        ;; Compare
        cmp     interrupts, #3
        bne     error
        mov     #pattern, r1
        mov     #readback, r2
        mov     #sector_words, r0
compare:
        cmp     (r1)+, (r2)+
        bne     error
        dec     r0
        bne     compare
        mov     #msg_ok, r1
        br      report
error:
        mov     #msg_error, r1
report:
        movb    (r1)+, r0
        beq     halt_to_system
        jsr     pc, putchar
        br      report
halt_to_system:
        bpt

;;; Transfer the last block
;;; @param R1 buffer
;;; @param R2 CS1 function, with CS1_IE_bm to wait for the interrupt
;;; @return PSW.N 1 if error
;;; @clobber R0
transfer:
        mov     #last_cylinder, @#RH70_DC
        mov     #RH70_DA, r0
        mov     #last_block, (r0)
        mov     r1, -(r0)       ; BA
        mov     #-sector_words, -(r0) ; WC
        clr     done
        mov     r2, -(r0)       ; CS1
        bit     #CS1_IE_bm, r2
        beq     transfer_poll
transfer_wait:
        tst     done            ; until an interrupt
        beq     transfer_wait
transfer_poll:
        tstb    (r0)            ; CS1_RDY_bm
        bpl     transfer_poll
        tst     (r0)            ; CS1_SC_bm
        rts     pc

putchar:
        bitb    #XCSR_READY_bm, @#DL11_XCSR
        beq     putchar
        movb    r0, @#DL11_XBUF
        rts     pc

interrupts:
        .word   0               ; RH70 interrupts taken
done:   .word   0               ; set by an interrupt

isr_rh70:
        inc     interrupts
        inc     done
        rti

msg_ok:
        .ascii  "RH70 OK"
        .byte   15, 12, 0
msg_error:
        .ascii  "RH70 error"
        .byte   15, 12, 0
msg_nodisk:
        .ascii  "RH70 no disk"
        .byte   15, 12, 0
        .even
