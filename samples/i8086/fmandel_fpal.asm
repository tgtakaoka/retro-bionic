;;; -*- mode: asm; mode: flyspell-prog; -*-
        cpu     8086
        include "usart.inc"

        org     VEC_RX*4
        dw      isr_rx, 0
        dw      isr_tx, 0

        org     1000H
stack:  equ     $

init:
        xor     ax, ax
        mov     ds, ax
        mov     es, ax
        mov     ss, ax
        mov     sp, stack
        call    init_io
        sti
        mov     cx, fpr
        push    cx
        mov     cx, 0           ; FERHND, the default error handler
        call    FSET            ; pops the FPR address

loop:
        call    fmandel
        call    newline
        jmp     loop

        include "fmandel_fpal.inc"
        include "io.inc"

;;; FPAL, translated by conv86.py from what fpal-conv.py makes of
;;; Intel's FPAL.LIB, at 4000H as on the 8080. Its code takes M, LDAX
;;; and XTHL through DS and SS, both 0.
        org     4000H
        include "fpal_i8086.inc"

        org     0FFFF0H
        jmpf    0:init

        end
