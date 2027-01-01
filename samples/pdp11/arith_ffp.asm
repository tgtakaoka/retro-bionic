;;; -*- mode: asm; mode: flyspell-prog; -*-
        include "ffp.asm"       ; the library, at FFP, and pdp11.inc

;;; DL11 Asynchronous Line Interface
DL11    =       177560
DL11_VEC =      60
        include "dl11.inc"

        org     VEC_BPT
        .word   VEC_BPT, PSW_PRI7 ; for halt to system

        org     VEC_PWRFAIL
        .word   initialize, PSW_PRI7

        org     ORG_RESET
        jmp     @#initialize

        org     1000
stack   =       .
initialize:
        mov     #stack, sp
        ;; Initialize DL11
        clrb    @#DL11_RCSR     ; Disable Rx interrupt
        clrb    @#DL11_XCSR     ; Disable Tx interrupt
        jsr     pc, arith_ffp
        bpt                     ; halt to system

;;; Put newline
newline:
        mov     r0, -(sp)
        movb    #15, r0
        jsr     pc, putchar
        movb    #12, r0
        jsr     pc, putchar
        mov     (sp)+, r0
        rts     pc

;;; Put space
;;; @clobber R0
putspace:
        movb    #' , r0
;;; Put character
;;; @param R0 character
putchar:
        bitb    #XCSR_READY_bm, @#DL11_XCSR
        beq     putchar
        movb    r0, @#DL11_XBUF
        rts     pc

        include "arith_ffp.inc"
