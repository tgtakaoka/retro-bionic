        include "mc68000.inc"
RX_INT_TX_NO:   equ     WSB_8N1_gc|RIEB_bm
RX_INT_TX_INT:  equ     WSB_8N1_gc|RIEB_bm|TCB_EI_gc

        org     $1000
;;; Working space for fmandel.inc
vCA:    ds.l    1
vCB:    ds.l    1
vA:     ds.l    1
vB:     ds.l    1
vY:     ds.w    1
vX:     ds.w    1
vI:     ds.w    1

        org     $2000
rx_queue_size:  equ     128
rx_queue:       ds.b    rx_queue_size
tx_queue_size:  equ     128
tx_queue:       ds.b    tx_queue_size

stack:  equ     $1000           ; SSP: a push decrements it first

        org     VEC_ACIA
        dc.l    isr_acia

        org     VEC_RESET
        dc.l    stack
        dc.l    initialize

        org     $0400
initialize:
        lea     (rx_queue).w,a0
        move.w  #rx_queue_size,d0
        bsr.w   queue_init
        lea     (tx_queue).w,a0
        move.w  #tx_queue_size,d0
        bsr.w   queue_init
        ;; initialize ACIA
        move.b  #CDS_RESET_gc,(ACIA_control).w ; master reset
        move.b  #RX_INT_TX_NO,(ACIA_control).w
        andi    #INTR_ON,sr     ; enable interrupts

loop:
        bsr.w   fmandel
        bsr.w   newline
        lea     (tx_queue).w,a0
        bsr.w   queue_wait_empty
        bra.s   loop

;;; Get character
;;; @return D0.B
;;; @return CCR.C 0 if no character
getchar:
        move.l  a0,-(sp)
        lea     (rx_queue).w,a0
        ori     #INTR_OFF,sr    ; disable interrupts
        bsr.w   queue_remove
        andi    #INTR_ON,sr     ; enable interrupts
        movea.l (sp)+,a0        ; MOVEA leaves CCR alone
        rts

;;; Put character
;;; @param D0.B
putspace:
        move.b  #' ',d0
        bra.s   putchar

newline:
        move.b  #$0D,d0
        bsr.s   putchar
        move.b  #$0A,d0
putchar:
        move.l  a0,-(sp)
        lea     (tx_queue).w,a0
putchar_retry:
        ori     #INTR_OFF,sr    ; disable interrupts
        bsr.w   queue_add
        andi    #INTR_ON,sr     ; enable interrupts
        bcc.s   putchar_retry   ; branch if queue is full
        move.b  #RX_INT_TX_INT,(ACIA_control).w ; enable Tx interrupt
        movea.l (sp)+,a0
        rts

        include "fmandel.inc"
        include "queue.inc"

isr_acia:
        movem.l d0-d1/a0,-(sp)
        move.b  (ACIA_status).w,d1
        btst    #7,d1           ; IRQF
        beq.s   isr_acia_exit
        btst    #0,d1           ; RDRF
        beq.s   isr_acia_send
        move.b  (ACIA_data).w,d0 ; receive character
        lea     (rx_queue).w,a0
        bsr.w   queue_add
isr_acia_send:
        btst    #1,d1           ; TDRE
        beq.s   isr_acia_exit
        lea     (tx_queue).w,a0
        bsr.w   queue_remove
        bcc.s   isr_acia_send_empty
        move.b  d0,(ACIA_data).w ; send character
isr_acia_exit:
        movem.l (sp)+,d0-d1/a0
        rte
isr_acia_send_empty:
        move.b  #RX_INT_TX_NO,(ACIA_control).w ; disable Tx interrupt
        movem.l (sp)+,d0-d1/a0
        rte

;;; The MC68343 Fast Floating-Point Firmware, which mc68343-conv.py
;;; converts from Motorola's sources, in a block of its own.
        org     $3000
        include "mc68343.inc"
