;;; -*- mode: asm; mode: flyspell-prog; -*-
        .include "mos6502.inc"
        .include "ffp_entry.inc" ; ffp.asm, loaded apart

;;; MC6850 Asynchronous Communication Interface Adapter
ACIA    =       $DF00
        .include "mc6850.inc"
RX_INT_TX_NO    =       WSB_8N1_gc|RIEB_bm
RX_INT_TX_INT   =       WSB_8N1_gc|RIEB_bm|TCB_EI_gc

        *=      VEC_NMI
        .word   isr_nmi

        *=      VEC_IRQ
        .word   isr_irq

        *=      VEC_RESET
        .word   initialize

        *=      $80
queue_tmp:
        *=      *+2
rx_queue:
        *=      *+queue_buf
        .word   $2000           ; buffer address
rx_queue_size   =       128
tx_queue:
        *=      *+queue_buf
        .word   $2000 + rx_queue_size ; buffer address
tx_queue_size   =       128

;;; Working space for fmandel_ffp.inc, below ffp.asm's FPA at $60
        *=      $20
vKCA:   *=      *+4             ; 0.0458
vKCB:   *=      *+4             ; 0.08333
vK4:    *=      *+4             ; 4.0
vCA:    *=      *+4
vCB:    *=      *+4
vA:     *=      *+4
vB:     *=      *+4
vQ:     *=      *+4
vT:     *=      *+4
vY:     *=      *+1
vX:     *=      *+1
vI:     *=      *+1

        *=      $1000
stack   =       $01FF
initialize:
        ldx     #stack & $FF
        txs
        cld                     ; D is undefined after reset
        ldx     #rx_queue
        lda     #rx_queue_size
        jsr     queue_init
        ldx     #tx_queue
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
        jmp     loop

;;; Get character
;;; @return A
;;; @return P.C 1 if no character
;;; @clobber X Y
getchar:
        ldx     #rx_queue
        sei                     ; disable IRQ
        jsr     queue_remove
        cli
        rts

;;; Put character
;;; @param A
;;; @clobber X Y
putchar:
        pha
putchar_retry:
        ldx     #tx_queue
        sei                     ; disable IRQ
        jsr     queue_add
        cli                     ; enable IRQ
        bcs     putchar_retry   ; queue is full
        lda     #RX_INT_TX_INT  ; enable Tx interrupt
        sta     ACIA_control
        pla
        rts

;;; Put newline
;;; @clobber A X Y
newline:
        lda     #$0D
        jsr     putchar
        lda     #$0A
        jmp     putchar

;;; Put space
;;; @clobber A X Y
putspace:
        lda     #' '
        jmp     putchar

        .include "fmandel_ffp.inc"
        .include "queue.inc"

isr_irq:
        cld                     ; NMOS 6502 keeps D on interrupt
        pha                     ; save A
        txa
        pha                     ; save X
        tya
        pha                     ; save Y
        lda     ACIA_status
        and     #IRQF_bm
        beq     isr_irq_exit
        lda     ACIA_status
        and     #RDRF_bm
        beq     isr_irq_send
        lda     ACIA_data       ; receive character
        ldx     #rx_queue
        jsr     queue_add
isr_irq_send:
        lda     ACIA_status
        and     #TDRE_bm
        beq     isr_irq_exit
        ldx     #tx_queue
        jsr     queue_remove
        bcs     isr_irq_send_empty
        sta     ACIA_data       ; send character
isr_irq_exit:
        pla                     ; restore Y
        tay
        pla                     ; restore X
        tax
        pla                     ; restore A
        rti                     ; restore P and PC
isr_irq_send_empty:
        lda     #RX_INT_TX_NO
        sta     ACIA_control    ; disable Tx interrupt
        bne     isr_irq_exit    ; always branch

isr_nmi:
        brk
        .byte   0               ; halt to system
