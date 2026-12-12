*** -*- mode: asm; mode: flyspell-prog; -*-

*** Our own fast single precision, ../tms9900/ffp.inc's FADD and FSUB
*** rewritten with the TMS99105's double-word instructions: AM and SM
*** add and subtract the mantissas, SLAM and SRAM shift them. The same
*** spec and registers: A and the result in R0:R1, B in R2:R3, R0-R8
*** scratch; the routines run in the caller's workspace.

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
*** The 24-bit mantissas add as they are; a subtraction takes them from
*** bit 31, so the smaller one keeps a guard byte of what it loses.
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
        ori     R6, >0080
        mov     R1, R7          R6:R7=A's mantissa
        andi    R2, >007F
        ori     R2, >0080       R2:R3=B's mantissa
*** R6:R7+R2:R3 shifted right by the exponent difference<<7 in R4
fadd_align:
        a       R4, R4          R4=exponent difference<<8
        ci      R4, 16*256
        jhe     fadd_far
        mov     R4, R0
        sram    R2, R0          the smaller aligned to the bigger
fadd_add:
        am      R2, R6
        ci      R6, >0100
        jhe     fadd_over
*** R0:R1=R6:R7 with R8=sign|(exponent-1)<<7
fadd_pack:
        a       R8, R6          the hidden bit makes the exponent
        mov     R6, R0
        mov     R7, R1
        rt
fadd_over:
        sram    R6, 1
        ai      R8, 128
        coc     @ffp_k7f00, R8
        jne     fadd_pack
        mov     R8, R0          exponent >FF
        jmp     ffp_clamp
fadd_far:
        ci      R4, 25*256
        jhe     fadd_pack       the smaller is below the bigger's last bit
        mov     R2, R3
        clr     R2
        ai      R4, -16*256
        mov     R4, R0
        sram    R2, R0
        jmp     fadd_add
fadd_b_big:
        neg     R4
        mov     R2, R8
        andi    R8, >FF80
        ai      R8, -128        R8=sign|(exponent-1)<<7
        mov     R2, R6
        andi    R6, >007F
        ori     R6, >0080
        mov     R3, R7          R6:R7=B's mantissa
        mov     R0, R2
        andi    R2, >007F
        ori     R2, >0080
        mov     R1, R3          R2:R3=A's mantissa
        jmp     fadd_align
fadd_same:
        mov     R0, R8
        andi    R8, >FF80
        ai      R8, -128        R8=sign|(exponent-1)<<7
        mov     R0, R6
        andi    R6, >007F
        ori     R6, >0080
        mov     R1, R7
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
        ori     R6, >0080
        mov     R1, R7          R6:R7=A's mantissa
        andi    R2, >007F
        ori     R2, >0080       R2:R3=B's mantissa
*** R6:R7-R2:R3, the mantissas from bit 31, the smaller shifted right
*** by the exponent difference<<7 in R4
fsub_align:
        slam    R6, 8
        ci      R4, 25*128
        jhe     fsub_pack       the smaller is below the bigger's last bit
        a       R4, R4          R4=exponent difference<<8
        li      R0, 8*256
        s       R4, R0
        jlt     fsub_right
        slam    R2, R0          up by 8-difference
        jmp     fsub_sub
fsub_right:
        neg     R0
        ci      R0, 16*256
        jhe     fsub_far
        sram    R2, R0          down by difference-8
fsub_sub:
        sm      R2, R6
*** Normalize R6:R7, nonzero, down from (exponent-1)<<7 in R5
fsub_norm:
        jlt     fsub_pack
fsub_byte:
        ci      R6, >0080
        jhe     fsub_bit
        slam    R6, 8           a byte at a time
        ai      R5, -8*128
        jlt     fsub_zero
        jmp     fsub_byte
fsub_bit:
        ai      R5, -128
        jlt     fsub_zero
        slam    R6, 1
        jgt     fsub_bit
*** R0:R1=R6:R7 from bit 31 with R5=(exponent-1)<<7, R8=sign
fsub_pack:
        sram    R6, 8
        andi    R6, >00FF
        a       R5, R6          the hidden bit makes the exponent
        soc     R8, R6
        mov     R6, R0
        mov     R7, R1
        rt
fsub_zero:
        clr     R0
        clr     R1
        rt
fsub_far:
        mov     R2, R3          down by 24
        clr     R2
        jmp     fsub_sub
fsub_b_big:
        neg     R4
        mov     R2, R8
        andi    R8, >8000       R8=sign
        ai      R5, -128        R5=(exponent-1)<<7
        mov     R2, R6
        andi    R6, >007F
        ori     R6, >0080
        mov     R3, R7          R6:R7=B's mantissa
        mov     R0, R2
        andi    R2, >007F
        ori     R2, >0080
        mov     R1, R3          R2:R3=A's mantissa
        jmp     fsub_align
fsub_same:
        mov     R0, R8
        andi    R8, >8000       R8=sign
        ai      R5, -128        R5=(exponent-1)<<7
        mov     R0, R6
        andi    R6, >007F
        ori     R6, >0080
        mov     R1, R7
        andi    R2, >007F
        ori     R2, >0080
        sm      R2, R6
        jgt     fsub_same_norm
        jeq     fsub_zero
        inv     R6              B is bigger
        neg     R7
        jne     fsub_same_negated
        inc     R6
fsub_same_negated:
        ai      R8, >8000
fsub_same_norm:
        slam    R6, 8
        jmp     fsub_norm
