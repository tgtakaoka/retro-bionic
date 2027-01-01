;;; -*- mode: asm; mode: flyspell-prog; -*-
;;; Print characters through a polled USART.

;;; Put character
;;; @param AL
putchar:
        push    ax
putchar_loop:
        in      al, USARTS
        test    al, ST_TxRDY_bm
        jz      putchar_loop
        pop     ax
        out     USARTD, al
        ret

        align   2
newline:
        push    ax
        mov     al, 0DH
        call    putchar
        mov     al, 0AH
        call    putchar
        pop     ax
        ret

        align   2
putspace:
        push    ax
        mov     al, ' '
        call    putchar
        pop     ax
        ret
