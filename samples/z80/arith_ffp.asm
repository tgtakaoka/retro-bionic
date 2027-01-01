;;; -*- mode: asm; mode: flyspell-prog; -*-
        include "z80.inc"
        include "usart.inc"

        org     1000H
stack:  equ     $

        org     ORG_RESET
        jp      init_usart

        org     0100H
init_usart:
        ld      sp, stack
        xor     A               ; clear A
        out     (USARTC), A
        out     (USARTC), A
        out     (USARTC), A          ; safest way to sync mode
        ld      A, CMD_IR_bm
        out     (USARTC), A          ; reset
        nop
        nop
        ld      A, ASYNC_MODE
        out     (USARTC), A
        nop
        nop
        ld      A, RX_EN_TX_EN
        out     (USARTC), A

        call    arith_ffp
halt_to_system:
        ld      HL, ORG_RST38
        ld      (HL), 0FFH      ; RST 38H at its vector: exit to the debugger
        rst     38h

;;; Put character, waiting for TxRDY
;;; @param A
putchar:
        push    AF
putchar_loop:
        in      A, (USARTS)
        bit     ST_TxRDY_bp, A
        jr      Z, putchar_loop
        pop     AF
        out     (USARTD), A
        ret

newline:
        push    AF
        ld      A, 0DH
        call    putchar
        ld      A, 0AH
        call    putchar
        pop     AF
        ret

putspace:
        push    AF
        ld      A, ' '
        call    putchar
        pop     AF
        ret

        include "arith_ffp.inc"

        include "ffp.asm"       ; the library, at FFP, and the end
