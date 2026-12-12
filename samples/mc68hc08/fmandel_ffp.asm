        include "mc68hc08az0.inc"

;;; MC6850 Asynchronous Communication Interface Adapter
ACIA:   equ     $FFE0
        include "../mc6800/mc6850.inc"

rx_queue_size:  equ     128
tx_queue_size:  equ     128
RX_INT_TX_NO:   equ     WSB_8N1_gc|RIEB_bm
RX_INT_TX_INT:  equ     WSB_8N1_gc|RIEB_bm|TCB_EI_gc

        org     $2000
rx_queue:
        rmb     rx_queue_size
tx_queue:
        rmb     tx_queue_size

        org     $70
;;; Working space for fmandel_ffp.inc; ffp.asm has 50-6F
vCA:    rmb     4
vCB:    rmb     4
vA:     rmb     4
vB:     rmb     4
vP:     rmb     4
vQ:     rmb     4
vT:     rmb     4
kCA:    rmb     4
kCB:    rmb     4
k4:     rmb     4
vY:     rmb     1
vX:     rmb     1
vI:     rmb     1

        org     VEC_IRQ
        fdb     isr_irq

        org     VEC_SWI
        fdb     VEC_SWI         ; halt to system

        org     VEC_RESET
        fdb     initialize

        org     $1000
stack:  equ     *
initialize:
        ldhx    #stack
        txs
        ldhx    #rx_queue
        lda     #rx_queue_size
        jsr     queue_init
        ldhx    #tx_queue
        lda     #tx_queue_size
        jsr     queue_init
        ;; initialize ACIA
        lda     #CDS_RESET_gc   ; master reset
        sta     ACIA_control
        lda     #RX_INT_TX_NO
        sta     ACIA_control
        cli                     ; enable IRQ

loop:
        jsr     fmandel
        jsr     newline
        bra     loop

;;; Get character
;;; @clobber HX
;;; @return A
;;; @return CC.C 0 if no char received
getchar:
        ldhx    #rx_queue
        sei                     ; disable IRQ
        jsr     queue_remove
        cli                     ; enable IRQ
        rts

;;; Put a space, CR LF (newline) or char A (putchar)
;;; @param A char for putchar
;;; @clobber A HX
putspace:
        lda     #' '
        bra     putchar
newline:
        lda     #$0D
        bsr     putchar
        lda     #$0A
putchar:
        ldhx    #tx_queue
putchar_retry:
        sei                     ; disable IRQ
        jsr     queue_add
        cli                     ; enable IRQ
        bcc     putchar_retry   ; branch if queue is full
        lda     #RX_INT_TX_INT  ; enable Tx interrupt
        sta     ACIA_control
putchar_exit:
        rts

        include "fmandel_ffp.inc"
        include "ffp_entry.inc" ; ffp.asm, loaded apart
        include "queue.inc"

isr_irq:
        pshh                    ; interrupts don't stack H
        lda     ACIA_status
        bit     #IRQF_bm
        beq     isr_irq_exit
        lda     ACIA_status
        bit     #RDRF_bm
        beq     isr_irq_send
        lda     ACIA_data       ; receive character
        ldhx    #rx_queue
        jsr     queue_add
isr_irq_send:
        lda     ACIA_status
        bit     #TDRE_bm
        beq     isr_irq_exit
        ldhx    #tx_queue
        jsr     queue_remove
        bcc     isr_irq_send_empty
        sta     ACIA_data       ; send character
isr_irq_exit:
        pulh
        rti
isr_irq_send_empty:
        lda     #RX_INT_TX_NO
        sta     ACIA_control    ; disable Tx interrupt
        pulh
        rti
