;;; -*- mode: asm; mode: flyspell-prog; -*-
        include "i8080.inc"

;;; i8251 Universal Synchronous/Asynchronous Receiver/Transmitter
USART:          equ     40H
USARTD:         equ     USART+0 ; Receive/Transmit data
USARTS:         equ     USART+1 ; Status register
USARTC:         equ     USART+1 ; Control register
USARTRV:        equ     USART+2 ; Receive interrupt instruction (INST_RST*)
USARTTV:        equ     USART+3 ; Transmit interrupt instruction (INST_RST*)
        include "i8251.inc"
;;; Async 1stop 8data x16
ASYNC_MODE:     equ     MODE_STOP1_gc|MODE_LEN8_gc|MODE_BAUD_X16
;;; RTS/DTR, error reset, Rx enable, Tx enable
RX_EN_TX_EN:    equ     CMD_RTS_bm|CMD_DTR_bm|CMD_ER_bm|CMD_RxEN_bm|CMD_TxEN_bm
RX_EN_TX_DIS:   equ     CMD_RTS_bm|CMD_DTR_bm|CMD_ER_bm|CMD_RxEN_bm

        org     2000H
rx_queue_size:  equ     128
rx_queue:       ds      rx_queue_size
tx_queue_size:  equ     128
tx_queue:       ds      tx_queue_size

        org     1000H
stack:  equ     $

        org     0080H
;;; Working space for fmandel.inc
fpr:    ds      18              ; FPAL's floating-point record
vCA:    ds      4               ; the variables, low byte first
vCB:    ds      4
vA:     ds      4
vB:     ds      4
vP:     ds      4
vQ:     ds      4
vN:     ds      4               ; the 32-bit integer of FLTDS
vY:     ds      1
vX:     ds      1
vI:     ds      1

        org     ORG_RESET
        jmp     init

        org     ORG_RST5
        jmp     isr_intr_rx

        org     ORG_RST6
        jmp     isr_intr_tx

        org     0100H
init:
        lxi     sp, stack
        lxi     h, rx_queue
        mvi     b, rx_queue_size
        call    queue_init
        lxi     h, tx_queue
        mvi     b, tx_queue_size
        call    queue_init
init_usart:
        xra     a               ; clear A
        out     USARTC
        out     USARTC
        out     USARTC          ; safest way to sync mode
        mvi     a, CMD_IR_bm
        out     USARTC          ; reset
        nop
        nop
        mvi     a, ASYNC_MODE
        out     USARTC
        nop
        nop
        mvi     a, RX_EN_TX_DIS
        out     USARTC
        mvi     a, INST_RST5
        out     USARTRV         ; set RxRDY interrupt vector RST 5
        mvi     a, INST_RST6
        out     USARTTV         ; set TxRDY interrupt vector RST 6
        ei
        lxi     B, fpr
        push    B
        lxi     B, 0            ; FERHND, the default error handler
        call    FSET            ; pops the FPR address

loop:
        call    fmandel
        call    newline
        jmp     loop

;;; Get character
;;; @return A
;;; @return F.C 0 if no character
getchar:
        push    h
        lxi     h, rx_queue
        di
        call    queue_remove
        ei
        pop     h
        ret

;;; Put character
;;; @param A
putchar:
        push    psw
        push    h
        lxi     h, tx_queue
putchar_retry:
        di
        call    queue_add
        ei
        jnc     putchar_retry   ; branch if queue is full
        pop     h
        mvi     a, RX_EN_TX_EN  ; enable Tx
        out     USARTC
putchar_exit:
        pop     psw
        ret

;;; Put newline
;;; @clobber A
newline:
        mvi     A, 0DH
        call    putchar
        mvi     A, 0AH
        jmp     putchar

;;; Put space
;;; @clobber A
putspace:
        mvi     A, ' '
        jmp     putchar

;;; Halt to system
halt_to_system:
        hlt

        include "fmandel.inc"
        include "queue.inc"

;;; RxRDY interrupt: queue the received character
isr_intr_rx:
        push    psw
        in      USARTS
        ani     ST_RxRDY_bm
        jz      isr_intr_rx_exit
        in      USARTD          ; receive character
        push    h
        lxi     h, rx_queue
        call    queue_add
        pop     h
isr_intr_rx_exit:
        pop     psw
        ei
        ret

;;; TxRDY interrupt: send the next queued character, or disable Tx
;;; when the queue is empty
isr_intr_tx:
        push    psw
        in      USARTS
        ani     ST_TxRDY_bm
        jz      isr_intr_tx_exit
        push    h
        lxi     h, tx_queue
        call    queue_remove
        pop     h
        jnc     isr_intr_send_empty
        out     USARTD          ; send character
isr_intr_tx_exit:
        pop     psw
        ei
        ret
isr_intr_send_empty:
        mvi     a, RX_EN_TX_DIS
        out     USARTC          ; disable Tx
        pop     psw
        ei
        ret


;;; FPAL, which fpal-conv.py makes from Intel's FPAL.LIB, linked at
;;; 4000H like the ROM it could be.
        org     4000H
        include "fpal.inc"

        end
