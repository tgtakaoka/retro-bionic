*** -*- mode: asm; mode: flyspell-prog; -*-

*** Our own fast single-precision floating point, in the spirit of
*** Motorola's MC68343 Fast Floating Point: IEEE single layout, but
*** truncated results, no rounding modes, no infinities, NaNs or flags.
***
*** A biased exponent of 0 is zero, whatever the mantissa. Results never
*** have the exponent >FF, and operands with it are out of range: a zero
*** result is +0, an underflow +0, and an overflow the largest finite
*** number of its sign. FMUL drops the product of the operands' low
*** mantissa bytes, as FFP does.
***
*** A and the result are in R0:R1, B in R2:R3; R0-R8 are scratch, except
*** in FCMP, which keeps every register. The routines run in the
*** caller's workspace, so a TMS9995 caller with its workspace on chip
*** gets the fast registers.

*** FADD's ends, here within its jumps' reach
fadd_b_zero:
        mov     R0, R4
        andi    R4, >7F80
        jeq     ffp_zero        both are zero
        rt
fadd_a_zero:
        mov     R2, R0
        mov     R3, R1
        rt

*** The largest number of the sign in bit 15 of R0
ffp_clamp:
        andi    R0, >8000
        ori     R0, >7F7F
        seto    R1
        rt

ffp_zero:
        clr     R0
        clr     R1
        rt

ffp_k7f00:
        data    >7F00

*** FSUB: R0:R1=R0:R1-R2:R3
ffp_fsub:
        ai      R2, >8000
*** FADD: R0:R1=R0:R1+R2:R3
*** The 24-bit mantissas add as they are; a subtraction keeps a guard
*** byte of what the smaller one loses, as 32-bit mantissas would.
ffp_fadd:
        mov     R2, R5
        andi    R5, >7F80       R5=B's exponent<<7
        jeq     fadd_b_zero
        mov     R0, R4
        andi    R4, >7F80       R4=A's exponent<<7
        jeq     fadd_a_zero
        mov     R0, R8
        xor     R2, R8
        jlt     fadd_differ     the signs differ
        s       R5, R4          R4=(A's exponent-B's)<<7
        jlt     fadd_b_big
        jeq     fadd_same
        mov     R0, R8          A is bigger
        andi    R8, >FF80
        ai      R8, -128        R8=sign|(exponent-1)<<7
        mov     R0, R6
        andi    R6, >007F
        ori     R6, >0080       R6:R1=A's mantissa
        srl     R4, 7           R4=exponent difference
        ci      R4, 16
        jhe     fadd_b_far
        andi    R2, >007F
        ori     R2, >0080       R2:R3=B's mantissa
        mov     R4, R0
        srl     R3, R0          B aligned to A
        mov     R2, R4
        srl     R2, R0
        neg     R0
        sla     R4, R0
        soc     R4, R3
*** R6:R1=R6:R1+R2:R3
fadd_add:
        a       R3, R1
        jnc     fadd_add_high
        inc     R6
fadd_add_high:
        a       R2, R6
        ci      R6, >0100
        jhe     fadd_over
*** R0:R1=R6:R1 with R8=sign|(exponent-1)<<7
fadd_pack:
        a       R8, R6          the hidden bit makes the exponent
        mov     R6, R0
        rt
fadd_over:
        srl     R1, 1
        srl     R6, 1
        jnc     fadd_over_high
        ori     R1, >8000
fadd_over_high:
        ai      R8, 128
        coc     @ffp_k7f00, R8
        jne     fadd_pack
        mov     R8, R0          exponent >FF
        jmp     ffp_clamp
fadd_b_far:
        ci      R4, 25
        jhe     fadd_pack       B is below A's last bit
        andi    R2, >007F
        ori     R2, >0080
        mov     R2, R3
        clr     R2
        ai      R4, -16
        jeq     fadd_add
        mov     R4, R0
        srl     R3, R0
        jmp     fadd_add
fadd_b_big:
        neg     R4
        mov     R2, R8
        andi    R8, >FF80
        ai      R8, -128        R8=sign|(exponent-1)<<7
        mov     R2, R6
        andi    R6, >007F
        ori     R6, >0080       R6:R3=B's mantissa
        srl     R4, 7           R4=exponent difference
        ci      R4, 16
        jhe     fadd_a_far
        mov     R0, R2
        andi    R2, >007F
        ori     R2, >0080       R2:R1=A's mantissa
        mov     R4, R0
        srl     R1, R0          A aligned to B
        mov     R2, R4
        srl     R2, R0
        neg     R0
        sla     R4, R0
        soc     R4, R1
        jmp     fadd_add
fadd_a_far:
        ci      R4, 25
        jl      fadd_a_shift
        mov     R3, R1          A is below B's last bit
        jmp     fadd_pack
fadd_a_shift:
        mov     R0, R1
        andi    R1, >007F
        ori     R1, >0080
        clr     R2
        ai      R4, -16
        jeq     fadd_add
        mov     R4, R0
        srl     R1, R0
        jmp     fadd_add
fadd_same:
        mov     R0, R8
        andi    R8, >FF80
        ai      R8, -128        R8=sign|(exponent-1)<<7
        mov     R0, R6
        andi    R6, >007F
        ori     R6, >0080
        andi    R2, >007F
        ori     R2, >0080
        jmp     fadd_add        always carries
*** The signs differ: the magnitudes subtract
fadd_differ:
        s       R5, R4          R4=(A's exponent-B's)<<7
        jlt     fsub_b_big
        jeq     fsub_same
        mov     R0, R8          A is bigger
        andi    R8, >8000       R8=sign
        a       R4, R5
        ai      R5, -128        R5=(exponent-1)<<7
        mov     R0, R6
        andi    R6, >007F
        ori     R6, >0080       R6:R1=A's mantissa
        andi    R2, >007F
        ori     R2, >0080       R2:R3=B's mantissa
        srl     R4, 7           R4=exponent difference
        ci      R4, 16
        jhe     fsub_b_far
        mov     R4, R0
        mov     R3, R7
        srl     R3, R0          B aligned to A
        mov     R2, R4
        srl     R2, R0
        neg     R0
        sla     R7, R0          R7=what B loses
        sla     R4, R0
        soc     R4, R3
*** R6:R1:R7=R6:R1-R2:R3:R7, positive
fsub_sub:
        andi    R7, >FF00       the guard byte
        neg     R7
        jeq     fsub_low
        dec     R1
        joc     fsub_low
        dec     R6
fsub_low:
        s       R3, R1
        joc     fsub_high
        dec     R6
fsub_high:
        s       R2, R6
*** Normalize R6:R1:R7, nonzero, down from (exponent-1)<<7 in R5
fsub_norm:
        ci      R6, >0080
        jhe     fsub_pack
        mov     R6, R6
        jeq     fsub_byte
fsub_bit:
        ai      R5, -128
        jlt     fsub_zero
        a       R6, R6
        a       R1, R1
        jnc     fsub_bit_guard
        inc     R6
fsub_bit_guard:
        a       R7, R7
        jnc     fsub_bit_next
        inc     R1
fsub_bit_next:
        ci      R6, >0080
        jl      fsub_bit
*** R0:R1=R6:R1 with R5=(exponent-1)<<7, R8=sign
fsub_pack:
        a       R5, R6          the hidden bit makes the exponent
        soc     R8, R6
        mov     R6, R0
        rt
fsub_byte:
        ai      R5, -8*128      a byte at a time
        jlt     fsub_zero
        movb    R1, R6
        swpb    R6
        sla     R1, 8
        swpb    R7
        soc     R7, R1
        clr     R7
        jmp     fsub_norm
fsub_zero:
        clr     R0
        clr     R1
        rt
fsub_same:
        mov     R0, R8
        andi    R8, >8000       R8=sign
        ai      R5, -128        R5=(exponent-1)<<7
        mov     R0, R6
        andi    R6, >007F
        ori     R6, >0080
        andi    R2, >007F
        ori     R2, >0080
        clr     R7
        s       R3, R1
        joc     fsub_same_high
        dec     R6
fsub_same_high:
        s       R2, R6
        jlt     fsub_same_negative B is bigger
        jne     fsub_norm
        mov     R1, R1
        jne     fsub_norm
        jmp     fsub_zero
fsub_same_negative:
        inv     R6
        neg     R1
        jne     fsub_same_negated
        inc     R6
fsub_same_negated:
        ai      R8, >8000
        jmp     fsub_norm
fsub_b_far:
        ci      R4, 25
        jhe     fsub_pack       B is below A's last bit
        mov     R3, R7
        mov     R2, R3
        clr     R2
        ai      R4, -16
        jeq     fsub_sub
        mov     R4, R0
        srl     R7, R0
        mov     R3, R4
        srl     R3, R0
        neg     R0
        sla     R4, R0
        soc     R4, R7
        jmp     fsub_sub
fsub_b_big:
        neg     R4
        mov     R2, R8
        andi    R8, >8000       R8=sign
        ai      R5, -128        R5=(exponent-1)<<7
        andi    R2, >007F
        ori     R2, >0080       R2:R3=B's mantissa
        mov     R0, R6
        andi    R6, >007F
        ori     R6, >0080       R6:R1=A's mantissa
        srl     R4, 7           R4=exponent difference
        ci      R4, 16
        jhe     fsub_a_far
        mov     R4, R0
        mov     R1, R7
        srl     R1, R0          A aligned to B
        mov     R6, R4
        srl     R6, R0
        neg     R0
        sla     R7, R0          R7=what A loses
        sla     R4, R0
        soc     R4, R1
*** R6:R1:R7=R2:R3-R6:R1:R7, positive
fsub_rsub:
        andi    R7, >FF00       the guard byte
        neg     R7
        jeq     fsub_rlow
        dec     R3
        joc     fsub_rlow
        dec     R2
fsub_rlow:
        s       R1, R3
        joc     fsub_rhigh
        dec     R2
fsub_rhigh:
        s       R6, R2
        mov     R2, R6
        mov     R3, R1
        jmp     fsub_norm
fsub_a_far:
        ci      R4, 25
        jl      fsub_a_shift
        mov     R2, R6          A is below B's last bit
        mov     R3, R1
        jmp     fsub_pack
fsub_a_shift:
        mov     R1, R7
        mov     R6, R1
        clr     R6
        ai      R4, -16
        jeq     fsub_rsub
        mov     R4, R0
        srl     R7, R0
        mov     R1, R4
        srl     R1, R0
        neg     R0
        sla     R4, R0
        soc     R4, R7
        jmp     fsub_rsub
