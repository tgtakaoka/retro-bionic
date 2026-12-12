;;; -*- mode: asm; mode: flyspell-prog; -*-
;;; samples/arith/fmandel.c in float, by calls to our own fast floating
;;; point, ffp.hex, which L loads off the SD card.
        include "z380.inc"
        include "usart.inc"
        include "../z80/ffp_entry.inc"
ADDR_MASK:      equ     0148H   ; address bits memory decodes

        org     2000H
rx_queue_size:  equ     128
rx_queue:       ds      rx_queue_size
tx_queue_size:  equ     128
tx_queue:       ds      tx_queue_size

        org     1000H
stack:          equ     $

;;; Mode 2 vectors for the alternative setup commented out in init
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
        ld      A, 16
        ld      BC, ADDR_MASK
        out     (C), A          ; memory decodes 16 address bits
        ld      IX, rx_queue
        ld      B, rx_queue_size
        call    queue_init
        ld      IX, tx_queue
        ld      B, tx_queue_size
        call    queue_init
init_usart:
        xor     A               ; clear A
        outa    (USARTC), A
        outa    (USARTC), A
        outa    (USARTC), A          ; safest way to sync mode
        ld      A, CMD_IR_bm
        outa    (USARTC), A          ; reset
        nop
        nop
        ld      A, ASYNC_MODE
        outa    (USARTC), A
        nop
        nop
        ld      A, RX_EN_TX_DIS
        outa    (USARTC), A

        db      3EH             ; LD A, n: the RST 28H opcode
        rst     28H
        outa    (USARTRV), A    ; set RxRDY interrupt vector RST 28H
        db      3EH             ; LD A, n: the RST 30H opcode
        rst     30H
        outa    (USARTTV), A    ; set TxRDY interrupt vector RST 30H
        im      0               ; execute the USART's RST vector

        ;; ld      A, HIGH vec_base
        ;; ld      I, A
        ;; ld      A, LOW vec_rx
        ;; outa    (USARTRV), A    ; set RxRDY interrupt vec_rx
        ;; ld      A, LOW vec_tx
        ;; outa    (USARTTV), A    ; set TxRDY interrupt vec_tx
        ;; im      2

        ei

loop:
        call    fmandel
        call    newline
        ld      IX, tx_queue
        call    queue_wait_empty
        jr      loop

;;; Get character
;;; @return A
;;; @return F.C 0 if no character
        align   2
getchar:
        push    IX
        ld      IX, rx_queue
        di
        call    queue_remove
        ei
        pop     IX
        ret

;;; Put newline
;;; @clobber A
        align   2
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
        push    IX
        ld      IX, tx_queue
putchar_retry:
        di
        call    queue_add
        ei
        jr      NC, putchar_retry ; branch if queue is full
        pop     IX
        ld      A, RX_EN_TX_EN  ; enable Tx
        outa    (USARTC), A
putchar_exit:
        pop     AF
        ret

;;; Put space
;;; @clobber A
        align   2
putspace:
        ld      A, ' '
        jr      putchar

;;; Halt to system
        align   2
halt_to_system:
        ld      A, 0FFH
        ld      (ORG_RST38), A  ; RST 38H at its vector: exit to the debugger
        rst     38H

        align   2
        include "../z80/fmandel_ffp.inc"

        include "queue.inc"
        include "queue_wait.inc"

        align   2
isr_intr_rx:
        ex      AF, AF'
        exall                   ; the ISR's own BC, DE, HL, IX and IY
        ina     A, (USARTS)
        bit     ST_RxRDY_bp, A
        jr      Z, isr_intr_rx_exit
        ina     A, (USARTD)     ; receive character
        ld      IX, rx_queue
        call    queue_add
isr_intr_rx_exit:
        exall
        ex      AF, AF'
        ei
        reti

        align   2
isr_intr_tx:
        ex      AF, AF'
        exall                   ; the ISR's own BC, DE, HL, IX and IY
        ina     A, (USARTS)
        bit     ST_TxRDY_bp, A
        jr      Z, isr_intr_tx_exit
        ld      IX, tx_queue
        call    queue_remove
        jr      NC,isr_intr_send_empty
        outa    (USARTD), A     ; send character
isr_intr_tx_exit:
        exall
        ex      AF, AF'
        ei
        reti
isr_intr_send_empty:
        ld      A, RX_EN_TX_DIS
        outa    (USARTC), A          ; disable Tx
        exall
        ex      AF, AF'
        ei
        reti

        end
