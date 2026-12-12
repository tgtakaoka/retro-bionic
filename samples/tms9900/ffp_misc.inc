*** -*- mode: asm; mode: flyspell-prog; -*-

*** FDIV, FCMP, FLTI, FLTL, FIXI and FIXL of ffp.inc, which the
*** TMS9995 and TMS99105 libraries share.

*** FDIV: R0:R1=R0:R1/R2:R3; a zero R2:R3 gives the largest number of
*** the sign. The quotient of the 24-bit mantissas, a bit at a time.
ffp_fdiv:
        mov     R0, R8
        xor     R2, R8          bit 15: the sign of the quotient
        mov     R2, R5
        andi    R5, >7F80
        jeq     fdiv_clamp      division by zero
        mov     R0, R4
        andi    R4, >7F80
        jeq     fdiv_zero
        s       R5, R4
        ai      R4, 127*128     R4=exponent<<7
        andi    R0, >007F
        ori     R0, >0080       R0:R1=A's mantissa
        andi    R2, >007F
        ori     R2, >0080       R2:R3=B's mantissa
        c       R0, R2
        jh      fdiv_divide
        jl      fdiv_shift
        c       R1, R3
        jhe     fdiv_divide
fdiv_shift:
        a       R0, R0          A's mantissa below B's: doubled
        a       R1, R1
        jnc     fdiv_shifted
        inc     R0
fdiv_shifted:
        ai      R4, -128
fdiv_divide:
        mov     R4, R5
        ai      R5, -128
        ci      R5, >7E80
        jh      fdiv_range
        clr     R6
        clr     R7              R6:R7=quotient
        li      R5, 24
fdiv_loop:
        a       R6, R6
        a       R7, R7
        jnc     fdiv_compare
        inc     R6
fdiv_compare:
        c       R0, R2
        jl      fdiv_next
        jh      fdiv_subtract
        c       R1, R3
        jl      fdiv_next
fdiv_subtract:
        s       R3, R1
        joc     fdiv_subtract_high
        dec     R0
fdiv_subtract_high:
        s       R2, R0
        inc     R7
fdiv_next:
        a       R0, R0
        a       R1, R1
        jnc     fdiv_count
        inc     R0
fdiv_count:
        dec     R5
        jne     fdiv_loop
        andi    R6, >007F
        soc     R4, R6
        andi    R8, >8000
        soc     R8, R6
        mov     R6, R0
        mov     R7, R1
        rt
fdiv_range:
        mov     R4, R4
        jeq     fdiv_zero       underflow
        ci      R4, >C000
        jhe     fdiv_zero
fdiv_clamp:
        mov     R8, R0
        b       @ffp_clamp
fdiv_zero:
        clr     R0
        clr     R1
        rt

*** FCMP: compare R0:R1 with R2:R3, ST as C of two longs leaves it for
*** JGT, JLT, JEQ and JNE; keeps every register
ffp_fcmp:
        mov     R0, R0
        jlt     fcmp_slow
        mov     R2, R2
        jlt     fcmp_slow
        ci      R0, >0080
        jl      fcmp_slow       A is zero
        ci      R2, >0080
        jl      fcmp_slow       B is zero
        c       R0, R2          both positive
        jne     fcmp_return
        c       R1, R3
        jh      fcmp_gt
        jeq     fcmp_return
fcmp_lt:
        c       @fcmp_k0, @fcmp_k1
        rt
fcmp_gt:
        c       @fcmp_k1, @fcmp_k0
fcmp_return:
        rt
fcmp_slow:
        czc     @fcmp_kexp, R0
        jeq     fcmp_a_zero
        czc     @fcmp_kexp, R2
        jeq     fcmp_b_zero
        mov     R0, R0
        jgt     fcmp_gt         A positive, B negative
        mov     R2, R2
        jgt     fcmp_lt         A negative, B positive
        c       R2, R0          both negative: the magnitudes reversed
        jne     fcmp_return
        c       R3, R1
        jh      fcmp_gt
        jeq     fcmp_return
        jmp     fcmp_lt
fcmp_a_zero:
        czc     @fcmp_kexp, R2
        jeq     fcmp_eq
        mov     R2, R2
        jlt     fcmp_gt
        jmp     fcmp_lt
fcmp_b_zero:
        mov     R0, R0
        jlt     fcmp_lt
        jmp     fcmp_gt
fcmp_eq:
        c       R0, R0
        rt
fcmp_k0:
        data    0
fcmp_k1:
        data    1
fcmp_kexp:
        data    >7F80

*** FLTI: R0:R1=float(R1)
ffp_flti:
        clr     R0
        mov     R1, R8          bit 15: the sign
        jeq     flti_return
        jgt     flti_positive
        neg     R1
flti_positive:
        andi    R8, >8000
        li      R5, (127+15-1)*128 (exponent-1)<<7 if bit 15 is the top one
        ci      R1, >0100
        jhe     flti_bit
        swpb    R1              a byte at a time
        ai      R5, -8*128
flti_bit:
        mov     R1, R1
        jlt     flti_pack
flti_shift:
        ai      R5, -128
        a       R1, R1
        jgt     flti_shift
flti_pack:
        mov     R1, R0
        swpb    R0
        andi    R0, >00FF
        a       R5, R0          the hidden bit makes the exponent
        soc     R8, R0
        swpb    R1
        andi    R1, >FF00
flti_return:
        rt
*** FLTL: R0:R1=float(R0:R1), truncated
ffp_fltl:
        mov     R0, R8
        jlt     fltl_negative
        jne     fltl_nonzero
        mov     R1, R1
        jne     fltl_nonzero
fltl_return:
        rt
fltl_negative:
        inv     R0
        neg     R1
        jne     fltl_nonzero
        inc     R0
fltl_nonzero:
        andi    R8, >8000       R8=sign
        li      R5, (127+31-1)*128 (exponent-1)<<7 if bit 31 is the top one
        mov     R0, R0
        jne     fltl_byte
        mov     R1, R0          a word at a time
        clr     R1
        ai      R5, -16*128
fltl_byte:
        ci      R0, >0100
        jhe     fltl_bit
        sla     R0, 8           a byte at a time
        mov     R1, R4
        srl     R4, 8
        soc     R4, R0
        sla     R1, 8
        ai      R5, -8*128
fltl_bit:
        mov     R0, R0
        jlt     fltl_pack
        a       R0, R0
        a       R1, R1
        jnc     fltl_shifted
        inc     R0
fltl_shifted:
        ai      R5, -128
        jmp     fltl_bit
fltl_pack:
        swpb    R0
        swpb    R1
        movb    R0, R1
        andi    R0, >00FF
        a       R5, R0          the hidden bit makes the exponent
        soc     R8, R0
        rt

*** FIXI: R1=int(R0:R1), truncated toward zero; out of range gives >7FFF
*** or >8000
ffp_fixi:
        mov     R0, R8          bit 15: the sign
        mov     R0, R5
        andi    R5, >7F80
        ci      R5, 127*128
        jl      fixi_zero       below 1
        ci      R5, (127+15)*128
        jhe     fixi_clamp
        swpb    R0
        swpb    R1
        movb    R0, R1
        ori     R1, >8000       R1=the mantissa's top 16 bits
        li      R0, (127+15)*128
        s       R5, R0
        srl     R0, 7           R0=142-exponent, the shift count
        srl     R1, R0
        mov     R8, R8
        jlt     fixi_negative
        rt
fixi_negative:
        neg     R1
        rt
fixi_zero:
        clr     R1
        rt
fixi_clamp:
        li      R1, >7FFF
        mov     R8, R8
        jgt     fixi_return
        inc     R1
fixi_return:
        rt

*** FIXL: R0:R1=int(R0:R1), truncated toward zero; out of range gives
*** >7FFFFFFF or >80000000
ffp_fixl:
        mov     R0, R8          bit 15: the sign
        mov     R0, R5
        andi    R5, >7F80
        ci      R5, 127*128
        jl      fixl_zero       below 1
        ci      R5, (127+31)*128
        jhe     fixl_clamp
        swpb    R0
        swpb    R1
        clr     R7
        movb    R1, R7
        movb    R0, R1
        ori     R1, >8000       R1:R7=the mantissa from bit 31
        li      R0, (127+31)*128
        s       R5, R0
        srl     R0, 7           R0=158-exponent, the shift count
        jeq     fixl_sign
        ci      R0, 16
        jhe     fixl_far
        srl     R7, R0
        mov     R1, R4
        srl     R1, R0
        neg     R0
        sla     R4, R0
        soc     R4, R7
        jmp     fixl_sign
fixl_far:
        mov     R1, R7
        clr     R1
        ai      R0, -16
        jeq     fixl_sign
        srl     R7, R0
fixl_sign:
        mov     R8, R8
        jgt     fixl_return
        inv     R1
        neg     R7
        jne     fixl_return
        inc     R1
fixl_return:
        mov     R1, R0
        mov     R7, R1
        rt
fixl_zero:
        clr     R0
        clr     R1
        rt
fixl_clamp:
        li      R0, >7FFF
        seto    R1
        mov     R8, R8
        jgt     fixl_clamp_return
        inc     R0
        clr     R1
fixl_clamp_return:
        rt
