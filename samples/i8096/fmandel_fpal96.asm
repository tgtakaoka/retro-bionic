;;; -*- mode: asm; mode: flyspell-prog; -*-
        include "i8096.inc"
        include "usart.inc"
        include "fpal96.inc"     ; FPAL96, linked at 4000H, loaded apart

        org     3000H
rx_queue_size:  equ     128
rx_queue:       dsb     rx_queue_size
tx_queue_size:  equ     128
tx_queue:       dsb     tx_queue_size

        org     1000H
stack:          equ     $

        org     VEC_EXTINT0     ; the 80C196NP and 80296SA's
        dcw     isr_intr
        org     VEC_EXTINT
        dcw     isr_intr

;;; FPAL96 takes 1CH-23H for PLMREG and 24H-2FH for its own registers.
        org     30H
A:      dsb     1
B:      dsb     1
HL:     dsw     1
DE:     dsw     1
        dsw     1
LV:     dsl     1               ; a long integer for FPLDINT

;;; fmandel workspace
vCA:    dsl     1
vCB:    dsl     1
vA:     dsl     1
vB:     dsl     1
vP:     dsl     1
vQ:     dsl     1
vT:     dsl     1
vY:     dsw     1
vX:     dsw     1
vI:     dsb     1

        org     ORG_RESET
init:
        ld      SP, #stack
        ldb     INT_MASK, #INT_EXTINT ; enable EXTINT

        ld      HL, #rx_queue
        ldb     B, #rx_queue_size
        scall   queue_init
        ld      HL, #tx_queue
        ldb     B, #tx_queue_size
        scall   queue_init
init_usart:
        stb     ZERO, USARTC
        stb     ZERO, USARTC
        stb     ZERO, USARTC    ; safest way to sync mode
        ldb     A, #CMD_IR_bm
        stb     A, USARTC       ; reset
        nop
        nop
        ldb     A, #ASYNC_MODE
        stb     A, USARTC
        nop
        nop
        ldb     A, #RX_EN_TX_EN
        stb     A, USARTC
        ldb     A, #1
        stb     A, USARTRV      ; enable receive interrupt
        stb     A, USARTTV      ; enable transmit interrupt
        lcall   FPINIT

;;; An 80296SA can take an interrupt inside a call, after the call pushed
;;; its return address: it pushes that address again, and the handler
;;; returns past the callee. So code running with interrupts enabled
;;; disables them before each call, and the callee enables them again;
;;; FPAL96, which calls within itself, runs with them disabled.
loop:
        di
        scall   fmandel
        di
        scall   newline
        ld      HL, #tx_queue
        di
        scall   queue_wait_empty
        sjmp    loop

;;; Get character, called with interrupts disabled; enables them
;;; @return A
;;; @return F.C 0 if no character
getchar:
        push    HL
        ld      HL, #rx_queue
        scall   queue_remove
        ei
        pop     HL
        ret

;;; Put newline, called with interrupts disabled; enables them
;;; @clobber A
newline:
        ldb     A, #0DH
        scall   putchar
        ldb     A, #0AH
        di
        sjmp    putchar

;;; Put character, called with interrupts disabled; enables them
;;; @param A
putchar:
        push    A
        push    HL
        ld      HL, #tx_queue
putchar_retry:
        scall   queue_add
        ei
        jc      putchar_queued
        di                      ; the queue is full, retry
        sjmp    putchar_retry
putchar_queued:
        pop     HL
        ldb     A, #RX_EN_TX_EN ; enable Tx
        stb     A, USARTC
        pop     A
        ret

        include "fmandel.inc"
        include "queue.inc"
        include "queue_wait.inc"

        align   2
;;; EXTINT from the USART: queue a received character, then send the
;;; next queued one, or disable Tx when the queue is empty
isr_intr:
        pushf
        push    A               ; push A,B
        push    HL
        ldb     A, USARTS
        jbc     A, ST_RxRDY_bp, isr_intr_tx
        ldb     A, USARTD       ; receive character
        ld      HL, #rx_queue
        scall   queue_add
isr_intr_tx:
        ldb     A, USARTS
        jbc     A, ST_TxRDY_bp, isr_intr_exit
        ld      HL, #tx_queue
        scall   queue_remove
        jnc     isr_intr_send_empty
        stb     A, USARTD       ; send character
isr_intr_exit:
        pop     HL
        pop     A
        popf
        ret
isr_intr_send_empty:
        ldb     A, #RX_EN_TX_DIS
        stb     A, USARTC       ; disable Tx
        sjmp    isr_intr_exit

        end
