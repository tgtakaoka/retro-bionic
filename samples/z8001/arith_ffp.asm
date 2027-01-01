;;; -*- mode: asm; mode: flyspell-prog; -*-
        include "ffp.asm"       ; the library, at FFP, and z8001.inc
        include "../z8002/usart.inc"

        org     ORG_RESET
        word    0
        word    FCW_SEG|FCW_SN  ; segmented system mode, interrupts disabled
        word    CODE_SEG, init_usart-CODE

        org     CODE+0100H
init_usart:
        ldl     sp, #STACK
        clrb    rl0
        outb    USARTC, rl0
        outb    USARTC, rl0
        outb    USARTC, rl0     ; safest way to sync mode
        ldb     rl0, #CMD_IR_bm
        outb    USARTC, rl0     ; reset
        nop
        nop
        ldb     rl0, #ASYNC_MODE
        outb    USARTC, rl0
        nop
        nop
        ldb     rl0, #RX_EN_TX_EN
        outb    USARTC, rl0

        call    arith_ffp
halt_to_system:
        sc      #SC_EXIT

;;; Put character
;;; @param RL0
putchar:
        push    @sp, r0
putchar_loop:
        inb     rl0, USARTS
        bitb    rl0, #ST_TxRDY_bp
        jr      z, putchar_loop
        pop     r0, @sp
        outb    USARTD, rl0
        ret

newline:
        push    @sp, r0
        ldb     rl0, #0DH
        call    putchar
        ldb     rl0, #0AH
        call    putchar
        pop     r0, @sp
        ret

putspace:
        push    @sp, r0
        ldb     rl0, #' '
        call    putchar
        pop     r0, @sp
        ret

        include "arith_ffp.inc"
