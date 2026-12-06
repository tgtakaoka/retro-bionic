        include "mc68000.inc"
RX_INT_TX_NO:   equ     WSB_8N1_gc|RIEB_bm

        org     $2000
rx_queue_size:  equ     128
rx_queue:       ds.b    rx_queue_size
ticks:          ds.w    1       ; ticks taken

stack:  equ     $1000           ; SSP: a push decrements it first

        org     VEC_ACIA
        dc.l    isr_acia
        org     VEC_TICK
        dc.l    isr_tick

        org     VEC_RESET
        dc.l    stack
        dc.l    initialize

        org     $1000
initialize:
        lea     (rx_queue).w,a0
        move.w  #rx_queue_size,d0
        bsr.w   queue_init
        clr.w   (ticks).w
        ;; initialize ACIA
        move.b  #CDS_RESET_gc,(ACIA_control).w ; master reset
        move.b  #RX_INT_TX_NO,(ACIA_control).w
        ;; 60 ticks a second on their own vector
        move.b  #VECNUM_TICK,(TICK_intr).w
        move.b  #60,(TICK_rate).w
        move.b  #TICK_RUN_bm,(TICK_control).w
        andi    #INTR_ON,sr     ; enable interrupts

;;; Echo each character once a tick has come after it.
loop:
        bsr.s   getchar
        bcc.s   loop
        tst.b   d0
        beq.s   halt_to_system
        move.w  (ticks).w,d1
wait_tick:
        cmp.w   (ticks).w,d1
        beq.s   wait_tick
        bsr.s   putchar
        bra.s   loop
halt_to_system:
        clr.b   (TICK_control).w ; stop the ticks
        illegal                 ; halt to system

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
putchar:
        btst    #1,(ACIA_status).w ; TDRE
        beq.s   putchar
        move.b  d0,(ACIA_data).w
        rts

        include "queue.inc"

isr_acia:
        movem.l d0-d1/a0,-(sp)
        move.b  (ACIA_status).w,d1
        btst    #0,d1           ; RDRF
        beq.s   isr_acia_exit
        move.b  (ACIA_data).w,d0 ; receive character
        lea     (rx_queue).w,a0
        bsr.w   queue_add
isr_acia_exit:
        movem.l (sp)+,d0-d1/a0
        rte

isr_tick:
        tst.b   (TICK_control).w ; acknowledge
        addq.w  #1,(ticks).w
        rte
