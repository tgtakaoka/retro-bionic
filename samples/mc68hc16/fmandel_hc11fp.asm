        include "mc68hc16z.inc"

;;; MC6850 Asynchronous Communication Interface Adapter at $FFE00:
;;; reached as ACIA_xxx,Z with ZK:IZ pointing at it.
ACIA_BASE:      equ     $FFE00
ACIA:           equ     0
        include "../mc6800/mc6850.inc"
RX_INT_TX_NO:   equ     WSB_8N1_gc|RIEB_bm
RX_INT_TX_INT:  equ     WSB_8N1_gc|RIEB_bm|TCB_EI_gc

        org     $1000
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

        org     $2000
rx_queue_size:  equ     128
rx_queue:       rmb     rx_queue_size
tx_queue_size:  equ     128
tx_queue:       rmb     tx_queue_size

stack:  equ     $1000-2         ; PSHM stores at SP, then decrements it

        org     VEC_IRQ1
        fdb     isr_irq

        org     VEC_SWI
        fdb     VEC_SWI         ; for halt to system

        org     VEC_RESET
        fdb     (ACIA_BASE>>16)<<8 ; ZK:SK:PK: Z in the ACIA's bank
        fdb     initialize
        fdb     stack
        fdb     ACIA_BASE&$FFFF ; IZ

        org     $0200
initialize:
        clrb
        tbek                    ; data, X and Y in bank 0
        tbxk
        tbyk
        lds     #stack
        ldx     #rx_queue
        ldab    #rx_queue_size
        jsr     queue_init
        ldx     #tx_queue
        ldab    #tx_queue_size
        jsr     queue_init
        ;; initialize ACIA
        ldaa    #CDS_RESET_gc   ; master reset
        staa    ACIA_control,z
        ldaa    #RX_INT_TX_NO
        staa    ACIA_control,z
        cli                     ; enable IRQ

loop:
        jsr     fmandel
        jsr     newline
        ldx     #tx_queue
        jsr     queue_wait_empty
        bra     loop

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

;;; Put character
;;; @param A
putspace:
        ldaa    #' '
        bra     putchar

newline:
        ldaa    #$0D
        bsr     putchar
        ldaa    #$0A
putchar:
        pshm    d,x
        ldx     #tx_queue
putchar_retry:
        sei                     ; disable IRQ
        jsr     queue_add
        cli                     ; enable IRQ
        bcc     putchar_retry   ; branch if queue is full
        ldaa    #RX_INT_TX_INT  ; enable Tx interrupt
        staa    ACIA_control,z
        pulm    d,x
        rts

        include "../mc68hc11/fmandel.inc"
        include "queue.inc"
        include "queue_wait.inc"

isr_irq:
        pshm    d,x             ; an interrupt stacks only PC and CCR
        ldab    ACIA_status,z
        bitb    #IRQF_bm
        beq     isr_irq_exit
        bitb    #RDRF_bm
        beq     isr_irq_send
        ldaa    ACIA_data,z     ; receive character
        ldx     #rx_queue
        jsr     queue_add
isr_irq_send:
        bitb    #TDRE_bm
        beq     isr_irq_exit
        ldx     #tx_queue
        jsr     queue_remove
        bcc     isr_irq_send_empty
        staa    ACIA_data,z     ; send character
isr_irq_exit:
        pulm    d,x
        rti
isr_irq_send_empty:
        ldaa    #RX_INT_TX_NO
        staa    ACIA_control,z  ; disable Tx interrupt
        pulm    d,x
        rti

;;; HC11FP, the AN974 floating-point package, ported to the CPU16, clear
;;; of the data at 1000 and the queues at 2000; the casts load it from the
;;; SD card as mc68hc16/hc11fp_mc68hc16.s19.
        org     $4000
        include "hc11fp_mc68hc16.inc"
