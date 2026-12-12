*** -*- mode: asm; mode: flyspell-prog; -*-

*** FMUL: R0:R1=R0:R1*R2:R3
*** Each mantissa is H, its top 16 bits, and L, its low 8 bits shifted
*** up 8; the product is H1*H2+(H1*L2)>>16+(L1*H2)>>16.
*** SWPB takes 13 cycles on the TMS9995, so the bytes move instead
*** through their addresses in the caller's workspace, on chip at FFP_WS.
R0L:    equ     FFP_WS+1        the low bytes of R0, R1, R2 and R3
R1L:    equ     FFP_WS+3
R2L:    equ     FFP_WS+5
R3L:    equ     FFP_WS+7
ffp_fmul:
        mov     R0, R8
        andi    R8, >7F80       R8=A's exponent<<7
        jeq     fmul_zero
        c       R0, R2
        jne     fmul_general
        c       R1, R3
        jeq     fmul_square
fmul_general:
        mov     R2, R7
        andi    R7, >7F80
        jeq     fmul_zero
        a       R7, R8          R8=the exponents' sum<<7
        mov     R0, R7
        xor     R2, R7
        andi    R7, >8000       R7=the sign of the product
        clr     R5
        movb    @R1L, R5        R5=L1
        movb    @R0L, R0
        movb    R1, @R0L
        ori     R0, >8000       R0=H1
        movb    @R2L, R2
        movb    R3, @R2L
        ori     R2, >8000       R2=H2
        movb    @R3L, R3
        andi    R3, >FF00       R3=L2
        mpy     R0, R3          R3=(H1*L2)>>16
        mpy     R2, R5          R5=(L1*H2)>>16
        mpy     R2, R0          R0:R1=H1*H2
        a       R5, R3
        jnc     fmul_add
        inc     R0
fmul_add:
        a       R3, R1
        jnc     fmul_norm
        inc     R0
*** R0:R1=the product, R8=the exponents' sum<<7, R7=sign
fmul_norm:
        mov     R0, R0
        jlt     fmul_top
        a       R0, R0
        a       R1, R1
        jnc     fmul_shifted
        inc     R0
fmul_shifted:
        ai      R8, -128
fmul_top:
        ai      R8, -127*128    (exponent-1)<<7
        ci      R8, >7E80
        jh      fmul_range
        movb    R1, @R1L
        movb    @R0L, R1        R1=the low word
        movb    R0, @R0L
        andi    R0, >00FF
        a       R8, R0          the hidden bit makes the exponent
        soc     R7, R0
        rt
*** A squared: H*H+2*((H*L)>>16), positive
fmul_square:
        a       R8, R8          R8=the exponents' sum<<7
        clr     R5
        movb    @R1L, R5        R5=L
        movb    @R0L, R0
        movb    R1, @R0L
        ori     R0, >8000       R0=H
        mpy     R0, R5          R5=(H*L)>>16
        mpy     R0, R0          R0:R1=H*H
        a       R5, R5
        jnc     fmul_square_add
        inc     R0
fmul_square_add:
        a       R5, R1
        jnc     fmul_square_norm
        inc     R0
fmul_square_norm:
        mov     R0, R0
        jlt     fmul_square_top
        a       R0, R0
        a       R1, R1
        jnc     fmul_square_shifted
        inc     R0
fmul_square_shifted:
        ai      R8, -128
fmul_square_top:
        ai      R8, -127*128    (exponent-1)<<7
        ci      R8, >7E80
        jh      fmul_square_range
        movb    R1, @R1L
        movb    @R0L, R1        R1=the low word
        movb    R0, @R0L
        andi    R0, >00FF
        a       R8, R0          the hidden bit makes the exponent
        rt
fmul_square_range:
        clr     R7              positive
fmul_range:
        ci      R8, >C000
        jhe     fmul_zero       underflow
        mov     R7, R0
        b       @ffp_clamp
fmul_zero:
        clr     R0
        clr     R1
        rt
