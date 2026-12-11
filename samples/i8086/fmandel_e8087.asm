;;; -*- mode: asm; mode: flyspell-prog; -*-
        cpu     8086
        fpu     on
        include "../i8086/usart.inc"
        include "e8087.inc"

;;; E8087's entries: INT 14H-17H for an ES, CS, SS or DS override, INT
;;; 18H-1FH for the escapes D8H-DFH, which scripts/e8087-fixup.py makes
;;; of each FWAIT and escape.
        org     14H*4
        dw      INT20, AQMED_SEG
        dw      INT21, AQMED_SEG
        dw      INT22, AQMED_SEG
        dw      INT23, AQMED_SEG
        dw      INT24, AQMED_SEG
        dw      INT25, AQMED_SEG
        dw      INT26, AQMED_SEG
        dw      INT27, AQMED_SEG
        dw      INT28, AQMED_SEG
        dw      INT29, AQMED_SEG
        dw      INT30, AQMED_SEG
        dw      INT31, AQMED_SEG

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
        fwait                   ; room for INT 1BH
        fninit
        sti

loop:
        call    fmandel
        call    newline
        jmp     loop

        include "../i8087/fmandel.inc"
        include "../i8086/io.inc"

        org     0FFFF0H
        jmpf    0:init

        end
