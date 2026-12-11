;;; -*- mode: asm; mode: flyspell-prog; -*-
        include "z280.inc"
        include "usart.inc"

        org     2000H
rx_queue_size:  equ     128
rx_queue:       ds      rx_queue_size
tx_queue_size:  equ     128
tx_queue:       ds      tx_queue_size

        org     0080H
;;; Working space for ../i8080/fmandel.inc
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

        org     1000H
stack:          equ     $

;;; Mode 2 vectors: I holds HIGH vec_base, the USART supplies the low byte
vec_base:       equ     $
        org     vec_base+12H
vec_rx: dw      isr_intr_rx
        org     vec_base+8AH
vec_tx: dw      isr_intr_tx

        org     ORG_RESET
        jp      init

        org     ORG_RST28
        jp      isr_intr_rx

        org     ORG_RST30
        jp      isr_intr_tx

        org     0100H
init:
        ld      SP, stack
        ld      HL, rx_queue
        ld      B, rx_queue_size
        call    queue_init
        ld      HL, tx_queue
        ld      B, tx_queue_size
        call    queue_init
init_usart:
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
        ld      A, RX_EN_TX_DIS
        out     (C), A

        ;; db      3EH          ; LD A, n
        ;; rst     28H
        ;; ld      BC, USARTRV
        ;; out     (C), A       ; set RxRDY interrupt vector RST 28H
        ;; db      3EH          ; LD A, n
        ;; rst     30H
        ;; ld      BC, USARTTV
        ;; out     (C), A       ; set TxRDY interrupt vector RST 30H
        ;; im      0

        ld      A, HIGH vec_base
        ld      I, A
        ld      A, LOW vec_rx
        ld      BC, USARTRV
        out     (C), A          ; set RxRDY interrupt vec_rx
        ld      A, LOW vec_tx
        ld      BC, USARTTV
        out     (C), A          ; set TxRDY interrupt vec_tx
        im      2

        ei
        ld      BC, fpr
        push    BC
        ld      BC, 0           ; FERHND, the default error handler
        call    FSET            ; pops the FPR address

loop:
        call    fmandel
        call    newline
        ld      HL, tx_queue
        call    queue_wait_empty
        jr      loop

        align   2
;;; Get character
;;; @return A
;;; @return F.C 0 if no character
getchar:
        push    HL
        ld      HL, rx_queue
        di
        call    queue_remove
        ei
        pop     HL
        ret

        align   2
;;; Put newline
;;; @clobber A
newline:
        ld      A, 0DH
        call    putchar
        ld      A, 0AH
        jr      putchar

        align   2
;;; Put character
;;; @param A
putchar:
        push    AF
        push    HL
        ld      HL, tx_queue
putchar_retry:
        di
        call    queue_add
        ei
        jr      NC, putchar_retry ; branch if queue is full
        pop     HL
        push    BC
        ld      a, RX_EN_TX_EN  ; enable Tx
        ld      BC, USARTC
        out     (C), A          ; (USARTC)
        pop     BC
putchar_exit:
        pop     AF
        ret

        align   2
;;; Put space
;;; @clobber A
putspace:
        ld      A, ' '
        jr      putchar

        align   2
;;; Halt to system
halt_to_system:
        ld      HL, ORG_RST38
        ld      (HL), 0FFH      ; RST 38H at its vector: exit to the debugger
        rst     38H

;;; The 8080's fmandel, which calls FPAL.
        align   2
        cpu     8080
        include "../i8080/fmandel.inc"
        cpu     z280

        include "queue.inc"
        include "queue_wait.inc"

        align   2
isr_intr_rx:
        push    AF
        push    BC
        ld      BC, USARTS
        in      A, (C)          ; (USARTS)
        bit     ST_RxRDY_bp, A
        jr      Z, isr_intr_rx_exit
        ld      BC, USARTD
        in      A, (C)          ; receive character
        push    HL
        ld      HL, rx_queue
        call    queue_add
        pop     HL
isr_intr_rx_exit:
        pop     BC
        pop     AF
        ei
        reti

        align   2
isr_intr_tx:
        push    AF
        push    BC
        ld      BC, USARTS
        in      A, (C)          ; (USARTS)
        bit     ST_TxRDY_bp, A
        jr      Z, isr_intr_tx_exit
        push    HL
        ld      HL, tx_queue
        call    queue_remove
        pop     HL
        jr      NC,isr_intr_send_empty
        ld      BC, USARTD
        out     (C), A          ; send character
isr_intr_tx_exit:
        pop     BC
        pop     AF
        ei
        reti
isr_intr_send_empty:
        ld      a, RX_EN_TX_DIS
        ld      BC, USARTC
        out     (C), A          ; disable Tx
        pop     BC
        pop     AF
        ei
        reti


;;; FPAL, which ../i8080/fpal-conv.py makes from Intel's FPAL.LIB, at
;;; 4000H as in samples/i8080, whose fpal.hex the card holds.
        org     4000H
        cpu     8080
        include "../i8080/fpal.inc"

        end
