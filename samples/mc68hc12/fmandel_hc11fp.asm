;;; -*- mode: asm; mode: flyspell-prog; -*-
        include "mc68hc912bd.inc"


;;; MC6850 Asynchronous Communication Interface Adapter
ACIA:   equ     $DF00
        include "../mc6800/mc6850.inc"
RX_INT_TX_NO:   equ     WSB_8N1_gc|RIEB_bm
RX_INT_TX_INT:  equ     WSB_8N1_gc|RIEB_bm|TCB_EI_gc

        org     DATA_ORG
;;; HC11FP floating-point accumulators
FPACC1EX:       rmb     1
FPACC1MN:       rmb     3
MANTSGN1:       rmb     1
FPACC2EX:       rmb     1
FPACC2MN:       rmb     3
MANTSGN2:       rmb     1
;;; Working space for fmandel.inc
vCA:    rmb     4
vCB:    rmb     4
vA:     rmb     4
vB:     rmb     4
vP:     rmb     4
vQ:     rmb     4
vY:     rmb     2
vX:     rmb     2
vI:     rmb     1

        org     QUEUE_ORG
rx_queue_size:  equ     128
rx_queue:       rmb     rx_queue_size
tx_queue_size:  equ     128
tx_queue:       rmb     tx_queue_size

stack:  equ     STACK_TOP           ; SP points at the last byte pushed

        org     VEC_IRQ
        fdb     isr_irq

        org     VEC_SWI
        fdb     VEC_SWI         ; for halt to system

        org     VEC_RESET
        fdb     initialize

        org     CODE_ORG
initialize:
        lds     #stack
        ldx     #rx_queue
        ldab    #rx_queue_size
        jsr     queue_init
        ldx     #tx_queue
        ldab    #tx_queue_size
        jsr     queue_init
        ;; initialize ACIA
        ldaa    #CDS_RESET_gc   ; master reset
        staa    ACIA_control
        ldaa    #RX_INT_TX_NO
        staa    ACIA_control
        cli                     ; enable IRQ

loop:
        jsr     fmandel
        jsr     newline
        ldx     #tx_queue
        jsr     queue_wait_empty
        bra     loop

        align   2
;;; Get character
;;; @return A
;;; @return CC.C 0 if no character
;;; @clobber X
getchar:
        sei                     ; disable IRQ
        ldx     #rx_queue
        jsr     queue_remove
        cli                     ; enable IRQ
        rts

        align   2
;;; Put character
;;; @param A
putspace:
        ldaa    #' '
        bra     putchar

newline:
        ldaa    #$0D
        bsr     putchar
        ldaa    #$0A
        bra     putchar
        align   2
putchar:
        pshx
        pshd
        ldx     #tx_queue
putchar_retry:
        sei                     ; disable IRQ
        jsr     queue_add
        cli                     ; enable IRQ
        bcc     putchar_retry   ; branch if queue is full
        ldaa    #RX_INT_TX_INT  ; enable Tx interrupt
        staa    ACIA_control
        puld
        pulx
        rts

        include "../mc68hc11/fmandel.inc"
        include "queue.inc"
        align   2
        include "../mc6801/queue_wait.inc"

        align   2
isr_irq:
        ldab    ACIA_status
        bitb    #IRQF_bm
        beq     isr_irq_exit
        bitb    #RDRF_bm
        beq     isr_irq_send
        ldaa    ACIA_data       ; receive character
        ldx     #rx_queue
        jsr     queue_add
isr_irq_send:
        bitb    #TDRE_bm
        beq     isr_irq_exit
        ldx     #tx_queue
        jsr     queue_remove
        bcc     isr_irq_send_empty
        staa    ACIA_data       ; send character
isr_irq_exit:
        rti
isr_irq_send_empty:
        ldaa    #RX_INT_TX_NO
        staa    ACIA_control    ; disable Tx interrupt
        rti

;;; HC11FP, the AN974 floating-point package, assembled for the CPU12;
;;; the casts load it from the SD card as mc68hc12/hc11fp.s19.
        org     $8000
        include "../mc68hc11/hc11fp.inc"
