;;; -*- mode: asm; mode: flyspell-prog; -*-
;;; Initialize the USART with its interrupts off. A V20/V30 leaves HLT
;;; on INTR even with IE clear, so a finished transmit must not raise one.
;;; @param AH the command, RX_EN_TX_EN or RX_EN_TX_DIS
;;; @clobber AL
init_usart:
        xor     al, al          ; clear AL
        out     USARTRV, al     ; disable RxRDY interrupt
        out     USARTTV, al     ; disable TxRDY interrupt
        out     USARTC, al
        out     USARTC, al
        out     USARTC, al      ; safest way to sync mode
        mov     al, CMD_IR_bm
        out     USARTC, al      ; reset
        nop
        nop
        mov     al, ASYNC_MODE
        out     USARTC, al
        nop
        nop
        mov     al, ah
        out     USARTC, al
        ret
