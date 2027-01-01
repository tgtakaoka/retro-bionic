;;; -*- mode: asm; mode: flyspell-prog; -*-
        cpu     ins8070
        include "ins8070.inc"

;;; MC6850 Asynchronous Communication Interface Adapter
ACIA    =       X'DF00
        include "mc6850.inc"
ACIA_C  =       0               ; ACIA control offset
ACIA_S  =       0               ; ACIA status offset
ACIA_D  =       1               ; ACIA data register offset

        .=      ORG_RESTART
        jmp     initialize

        .=      VEC_CALL15
        .dbyte  0               ; halt to system

        .=      X'1000
stack:
initialize:
        ld      SP, =stack
        ld      P2, =ACIA
        ld      A, =CDS_RESET_gc        ; Master reset
        st      A, ACIA_C, P2
        ld      A, =WSB_8N1_gc  ; 8 bits + No Parity + 1 Stop Bits
                                ; Transmit, Receive interrupts disabled
        st      A, ACIA_C, P2

        jsr     arith_ffp
        call    15              ; halt to system

        include "arith_ffp.inc"

putchar:
        pli     P2, =ACIA
        push    A
putchar_loop:
        ld      A, ACIA_S, P2
        and     A, =TDRE_bm
        bz      putchar_loop
putchar_data:
        pop     A
        st      A, ACIA_D, P2
        pop     P2
        ret

newline:
        ld      A, =X'0D
        jsr     putchar
        ld      A, =X'0A
        bra     putchar

putspace:
        ld      A, =' '
        bra     putchar

        include "ffp.asm"       ; the library, at FFP, and the end
