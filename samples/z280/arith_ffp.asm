;;; -*- mode: asm; mode: flyspell-prog; -*-
        include "z280.inc"
        include "usart.inc"

        org     1000H
stack:  equ     $

        org     ORG_RESET
        jp      init_usart

        org     0100H
init_usart:
        ld      sp, stack
        ld      BC, USARTC
        xor     A               ; clear A
        out     (C), A          ; (USARTC)
        out     (C), A          ; (USARTC)
        out     (C), A          ; safest way to sync mode
        ld      A, CMD_IR_bm
        out     (C), A          ; reset
        nop
        nop
        ld      A, ASYNC_MODE
        out     (C), A
        nop
        nop
        ld      A, RX_EN_TX_EN
        out     (C), A

        call    arith_ffp
halt_to_system:
        ld      HL, ORG_RST38
        ld      (HL), 0FFH      ; RST 38H at its vector: exit to the debugger
        rst     38H

        align   2
;;; Put character, waiting for TxRDY
;;; @param A
putchar:
        push    BC
        ld      BC, USARTS
        push    AF
putchar_loop:
        in      A, (C)          ; (USARTS)
        bit     ST_TxRDY_bp, A
        jr      Z, putchar_loop
        pop     AF
        ld      BC, USARTD
        out     (C), A          ; (USARTD)
        pop     BC
        ret

        align   2
newline:
        push    AF
        ld      A, 0DH
        call    putchar
        ld      A, 0AH
        call    putchar
        pop     AF
        ret

        align   2
putspace:
        push    AF
        ld      A, ' '
        call    putchar
        pop     AF
        ret

        include "../z80/arith_ffp.inc"

        include "ffp.asm"       ; the library, at FFP, and the end
