;;; -*- mode: asm; mode: flyspell-prog; -*-
;;; On the 80C186XL boards: INT0 in cascade mode, and an
;;; End Of Interrupt after each handler.
        cpu     80186
        include "../i8086/usart.inc"

        org     VEC_RX*4
        dw      isr_rx_eoi, 0
        dw      isr_tx_eoi, 0

        org     1000H
stack:  equ     $

init:
        xor     ax, ax
        mov     ds, ax
        mov     ss, ax
        mov     sp, stack
        call    init_io
        call    init_icu
        sti

loop:
        call    mandelbrot
        call    newline
        mov     bx, tx_queue
wait_tx:
        cmp     byte ptr [bx+queue_len], 0
        jne     wait_tx         ; until the frame is sent
        jmp     loop

        include "mandelbrot.inc"
        include "../i8086/io.inc"

        align   2
isr_rx_eoi:
        pushf
        callf   0:isr_rx
        jmp     isr_eoi

        align   2
isr_tx_eoi:
        pushf
        callf   0:isr_tx
        jmp     isr_eoi

        include "icu.inc"

        org     0FFFF0H
        jmpf    0:init

        end
