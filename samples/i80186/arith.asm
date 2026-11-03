;;; -*- mode: asm; mode: flyspell-prog; -*-
        cpu     80186
        include "../i8086/usart.inc"

        org     0100H
stack:  equ     1000H

init:
        xor     ax, ax
        mov     ds, ax
        mov     ss, ax
        mov     sp, stack
        mov     ah, RX_EN_TX_EN
        call    init_usart

        call    arith
halt_to_system:
        hlt

        include "../i8086/arith.inc"
        include "../i8086/init_usart.inc"

        org     0FFFF0H
        jmpf    0:init

        end
