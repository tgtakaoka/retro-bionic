*** -*- mode: asm; mode: flyspell-prog; -*-
*** samples/arith/fmandel.c in float, by calls to our own fast floating
*** point for the TMS9995, ffp.hex, which L loads off the SD card. Its
*** FMUL needs the workspace on chip at FFP_WS.
        include "tms9995.inc"
        include "ffp_entry.inc"

        *** MC6850 Asynchronous Communication Interface Adapter
ACIA:   equ     >0080
        include "../tms9900/mc6850.inc"

        org     VEC_RESET
        data    workspace
        data    initialize

        org     VEC_INT1
        data    workspace_int1
        data    int1_isr

        org     VEC_XOP15
        data    VEC_XOP15       for halt to system
        data    VEC_XOP15

hibyte: function v,(v)*256      Hi byte constant

        org     FFP_WS
workspace:
        bss     2*16            R0-R15
workspace_int1:
        bss     2*16            R0-R15

        org     >2000
stack:          equ     $
rx_queue_size:  equ     128
rx_queue:       bss     rx_queue_size
tx_queue_size:  equ     128
tx_queue:       bss     tx_queue_size

        org     >0200
initialize:
        li      R10, stack
        li      R9, rx_queue
        li      R0, rx_queue_size
        bl      @queue_init
        li      R9, tx_queue
        li      R0, tx_queue_size
        bl      @queue_init
        * Initialize ACIA
        li      R0, hibyte(CDS_RESET_gc)
        movb    R0, @ACIA_control       Master reset
        li      R0, hibyte(WSB_8N1_gc++RIEB_bm)
        movb    R0, @ACIA_control       8 bits + No Parity + 1 Stop Bits
        li      R0, hibyte(VEC_INT1)
        movb    R0, @ACIA_intr          set INT1 name for MC6850 emulator

loop:
        bl      @fmandel
        bl      @newline
        li      R9, tx_queue
        bl      @queue_wait_empty
        jmp     loop

        *** Get character
        *** @return R0
        *** @return ST.C 0 if no character
        *** @clobber R9
getchar:
        dect    R10
        mov     R11, *R10       Push return address
        dect    R10
        mov     R1, *R10        Push R1
        limi    0               Disable interrupt
        li      R9, rx_queue
        bl      @queue_remove
        limi    15              Enable interrupt
        mov     *R10+, R1       Pop R1
        mov     *R10+, R11      Pop return address
        rt

newline:
        dect    R10
        mov     R11, *R10       Push return address
        li      R0, hibyte(>0D)
        bl      @putchar
        li      R0, hibyte(>0A)
        bl      @putchar
        mov     *R10+, R11      Pop return address
        rt

        *** Queue R0 high byte for the Tx interrupt
        *** @clobber R9
putspace:
        li      R0, hibyte(' ')
putchar:
        dect    R10
        mov     R11, *R10       Push return address
        dect    R10
        mov     R1, *R10        Push R1
        limi    0               Disable interrupt
        li      R9, tx_queue
        bl      @queue_add
        limi    15              Enable interrupt
        li      R1, hibyte(TCB_EI_gc)
        socb    R1, @ACIA_control       Enable Tx interrupt
        mov     *R10+, R1       Pop R1
        mov     *R10+, R11      Pop return address
        rt

        include "../tms9900/fmandel_ffp.inc"
        include "../tms9900/queue.inc"
        include "../tms9900/queue_wait.inc"

        *** ACIA interrupt; runs in its own workspace, so no registers need saving
int1_isr:
        movb    @ACIA_status, R0
        andi    R0, hibyte(RDRF_bm)
        jeq     int1_isr_send   lo(R0) is cleared
        movb    @ACIA_data, R0
        li      R9, rx_queue
        bl      @queue_add
int1_isr_send:
        movb    @ACIA_status, R0
        andi    R0, hibyte(TDRE_bm)
        jeq     int1_isr_exit
        li      R9, tx_queue
        bl      @queue_remove
        jnc     int1_isr_send_empty
        movb    R0, @ACIA_data
int1_isr_exit:
        rtwp
int1_isr_send_empty:
        li      R1, hibyte(TCB_EI_gc)
        szcb    R1, @ACIA_control       Disable Tx interrupt
        rtwp
