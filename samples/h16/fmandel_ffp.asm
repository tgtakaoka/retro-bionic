;;; -*- mode: asm; mode: flyspell-prog; -*-
;;; samples/arith/fmandel.c in float, by calls to our own fast floating
;;; point, ffp.s19, which L loads off the SD card.
        include "hd641016.inc"
        include "ffp_entry.inc"

;;; MC6850 Asynchronous Communication Interface Adapter
ACIA:   equ     $FFDF00
        include "../mc6800/mc6850.inc"
RX_INT_TX_NO:   equ     WSB_8N1_gc|RIEB_bm
RX_INT_TX_INT:  equ     WSB_8N1_gc|RIEB_bm|TCB_EI_gc

        org     $2000
rx_queue_size:  equ     128
rx_queue:       .res.b  rx_queue_size
tx_queue_size:  equ     128
tx_queue:       .res.b  tx_queue_size
vY:     .res.w  1               ; fmandel's Y

stack:  equ     $1000

        org     VEC_IRQ0
        .data.l isr_irq

        org     VEC_TRAPA15
        .data.l VEC_TRAPA15     ; for halt to system

        org     VEC_RESET
        .data.l stack
        .data.l initialize

        org     $1000
initialize:
        mov.l   #rx_queue, r1
        mov.w   #rx_queue_size, r0
        bsr     queue_init
        mov.l   #tx_queue, r1
        mov.w   #tx_queue_size, r0
        bsr     queue_init
        ;; initialize ACIA
        mov.b   #CDS_RESET_gc, @ACIA_control ; master reset
        mov.b   #RX_INT_TX_NO, @ACIA_control
        ;; #IRQ0 autovectored and low-level triggered (ICR at reset), level 1
        mov.w   #IR0P_LOW_gc, @IPR2
        andc    #~$0700, sr     ; enable IRQ

loop:
        bsr     fmandel
        bsr     newline
        mov.l   #tx_queue, r1
        bsr     queue_wait_empty
        bra     loop

        align   2
;;; Get character
;;; @return R0
;;; @return CCR.C 0 if no character
getchar:
        stm.l   r1, @-sp
        orc     #$0700, sr      ; disable IRQ
        mov.l   #rx_queue, r1
        bsr     queue_remove
        andc    #~$0700, sr     ; enable IRQ
        ldm.l   @sp+, r1
        rts

        align   2
;;; Put character
;;; @param R0
putspace:
        mov.b   #' ', r0
        bra     putchar

        align   2
newline:
        mov.b   #$0D, r0
        bsr     putchar
        mov.b   #$0A, r0
        bra     putchar

        align   2
putchar:
        stm.l   r0-r1, @-sp
        mov.l   #tx_queue, r1
putchar_retry:
        orc     #$0700, sr      ; disable IRQ
        bsr     queue_add
        andc    #~$0700, sr     ; enable IRQ
        bcc     putchar_retry   ; branch if queue is full
        mov.b   #RX_INT_TX_INT, @ACIA_control ; enable Tx interrupt
        ldm.l   @sp+, r0-r1
        rts

        include "fmandel_ffp.inc"
        include "queue.inc"
        include "queue_wait.inc"

        align   2
isr_irq:
        stm.l   r0-r2, @-sp     ; an interrupt stacks only PC and SR
        mov.b   @ACIA_status, r2
        btst.b  #7, r2          ; IRQF
        beq     isr_irq_exit
        btst.b  #0, r2          ; RDRF
        beq     isr_irq_send
        mov.b   @ACIA_data, r0  ; receive character
        mov.l   #rx_queue, r1
        bsr     queue_add
isr_irq_send:
        btst.b  #1, r2          ; TDRE
        beq     isr_irq_exit
        mov.l   #tx_queue, r1
        bsr     queue_remove
        bcc     isr_irq_send_empty
        mov.b   r0, @ACIA_data  ; send character
isr_irq_exit:
        ldm.l   @sp+, r0-r2
        rte
isr_irq_send_empty:
        mov.b   #RX_INT_TX_NO, @ACIA_control ; disable Tx interrupt
        ldm.l   @sp+, r0-r2
        rte
