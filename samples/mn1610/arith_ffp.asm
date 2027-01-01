*** -*- mode: asm; mode: flyspell-prog; -*-
        include "ffp.asm"       the library, at FFP, and mn1610.inc
*** i8251 Universal Synchronous/Asynchronous Receiver/Transmitter
USART:  equ     X'80'
USARTD: equ     USART+0         Data register
USARTS: equ     USART+1         Status register
USARTC: equ     USART+1         Control register
        include "i8251.inc"
* Async 1stop 8data x16
ASYNC_MODE:     equ     MODE_STOP1_gc|MODE_LEN8_gc|MODE_BAUD_X16
* RTS/DTR, error reset, Rx enable, Tx enable
RX_EN_TX_EN:    equ     CMD_RTS_bm|CMD_DTR_bm|CMD_ER_bm|CMD_RxEN_bm|CMD_TxEN_bm

        loc     RESET_PSW
        dc      X'0000'         STR: Disable interrupt
        dc      initialize      IC

        loc     ZERO_PAGE
*** Zero-page pointers for indirect BAL to distant routines
I_putchar:      dc      putchar
I_newline:      dc      newline
I_arith_ffp:    dc      arith_ffp
I_print_load:   dc      print_load
I_print_result: dc      print_result
I_print_equal:  dc      print_equal
I_print_a:      dc      print_a
I_put_hex16:    dc      put_hex16
I_putspace:     dc      putspace
I_puts:         dc      puts
I_load_ab:      dc      load_ab
I_cases:        dc      cases
I_hex_digits:   dc      hex_digits
I_str_float:    dc      str_float
I_str_int:      dc      str_int
I_str_long:     dc      str_long
k000F:          dc      X'000F'
*** Working space for arith_ffp.inc
vCase:  ds      1               the case
vProc:  ds      1               its routine
vOp:    ds      1               its operator
vRh:    ds      1               a result's high word
vRl:    ds      1               a result's low word

        loc     X'0200'
stack:  equ     *-1
initialize:
        mvi     SP, hi(stack)
        bswp    SP, SP
        mvi     SP, lo(stack)
        bal     init_usart
        bal     (I_arith_ffp)
        h                       halt to system

init_usart:
        * Initialize USART
        eor     R0, R0          R0=0
        wt      R0, USARTC
        wt      R0, USARTC
        wt      R0, USARTC      Safest way to sync mode
        mvi     R0, CMD_IR_bm
        wt      R0, USARTC      Reset
        mv      R0, R0          delay
        mv      R0, R0          delay
        mvi     R0, ASYNC_MODE
        wt      R0, USARTC
        mv      R0, R0          delay
        mv      R0, R0          delay
        mvi     R0, RX_EN_TX_EN
        wt      R0, USARTC      Enable Rx/Tx
        ret

putspace:
        mvi     R0, ' '
        b       putchar
newline:
        mvi     R0, X'0D'       CR
        bal     putchar
        mvi     R0, X'0A'       NL
putchar:
        push    R0
putchar_wait:
        rd      R0, USARTS
        tbit    R0, ST_TxRDY_bp, nz     Skip if TxRDY=1
        b       putchar_wait
        pop     R0
        wt      R0, USARTD
        ret

        include "arith_ffp.inc"
