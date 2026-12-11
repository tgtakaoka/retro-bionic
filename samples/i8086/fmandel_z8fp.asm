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
        mov     ss, ax
        mov     sp, stack
        call    init_io
        sti

loop:
        call    fmandel
        call    newline
        jmp     loop

        include "fmandel_z8fp.inc"
        include "z8fp_entry.inc" ; z8fp.asm, loaded apart
        include "io.inc"

        org     0FFFF0H
        jmpf    0:init

        end
