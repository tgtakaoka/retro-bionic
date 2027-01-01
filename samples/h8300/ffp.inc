;;; -*- mode: asm; mode: flyspell-prog; -*-

;;; Our own fast single-precision floating point, in the spirit of
;;; Motorola's MC68343 Fast Floating Point: IEEE single layout, but
;;; truncated results, no rounding modes, no infinities, NaNs or flags.
;;; FADD, FSUB, FMUL and FCMP; ffp_misc.inc has the rest.
;;;
;;; A biased exponent of 0 is zero, whatever the mantissa. Results never
;;; have the exponent H'FF, and operands with it are out of range: a zero
;;; result is +0, an underflow +0, and an overflow the largest finite
;;; number of its sign. FMUL drops the product of the operands' low
;;; mantissa bytes, as FFP does.
;;;
;;; A and the result are in R0:R1, high word first, B in R2:R3; R2-R6
;;; are scratch, except in FCMP, which keeps every register. A's mantissa
;;; is in R0L:R1H:R1L and B's in R2L:R3H:R3L, the hidden bit set in place
;;; of the exponent's lowest.

;;; FCMP: compare R0:R1 with R2:R3, the flags as a signed compare of two
;;; longs; keeps every register
ffp_fcmp:
        mov.b   r2h, r2h
        ble     fcmp_slow       ; B is negative, zero or tiny
        cmp.w   r2, r0          ; A in order against a positive B
        bne     fcmp_return
        cmp.w   r3, r1
        beq     fcmp_return
        bhi     fcmp_greater
        andc    #~CCR_V&$FF, ccr
        orc     #CCR_N, ccr     ; less
fcmp_return:
        rts
fcmp_greater:
        andc    #~(CCR_N|CCR_V)&$FF, ccr
        rts
fcmp_slow:
        jmp     @fcmp_keys

;;; FSUB: R0:R1=R0:R1-R2:R3
ffp_fsub:
        bnot    #7, r2h
;;; FADD: R0:R1=R0:R1+R2:R3
ffp_fadd:
        mov.w   r0, r4
        add.w   r4, r4          ; R4H=A's exponent
        mov.w   r2, r5
        add.w   r5, r5          ; R5H=B's exponent
        cmp.w   r5, r4
        bhi     fadd_ordered
        blo     fadd_swap
        cmp.w   r3, r1
        bhs     fadd_ordered
fadd_swap:
        mov.w   r0, r6
        mov.w   r2, r0
        mov.w   r6, r2
        mov.w   r1, r6
        mov.w   r3, r1
        mov.w   r6, r3
        mov.b   r4h, r6l
        mov.b   r5h, r4h
        mov.b   r6l, r5h
fadd_ordered:                   ; |A|>=|B|
        mov.b   r5h, r5h
        beq     fadd_b_zero
        mov.b   r4h, r6l
        sub.b   r5h, r6l        ; R6L=exponent difference
        cmp.b   #25, r6l
        bhs     fadd_return     ; B is below A's last bit
        bset    #7, r0l
        bset    #7, r2l
        mov.b   r0h, r5h
        xor.b   r2h, r5h        ; negative if the signs differ
        mov.b   #0, r2h         ; R2H=8 bits below B's mantissa
        cmp.b   #8, r6l
        bhs     fadd_byte
fadd_bits:
        mov.b   r6l, r6l
        beq     fadd_aligned
fadd_bit:
        shlr.b  r2l
        rotxr.b r3h
        rotxr.b r3l
        rotxr.b r2h
        dec.b   r6l
        bne     fadd_bit
fadd_aligned:                   ; B's mantissa is shifted down by R6L
        mov.b   r5h, r5h
        bmi     fsub_sub
        add.w   r3, r1
        addx.b  r2l, r0l
        bcs     fadd_carry
fadd_exponent:
        bld     #0, r4h
        bst     #7, r0l         ; the exponent's lowest bit back
fadd_return:
        rts
fadd_carry:
        rotxr.b r0l             ; the carry back in
        rotxr.b r1h
        rotxr.b r1l
        inc.b   r4h
        bld     #0, r4h
        bcc     fadd_carry_even
        cmp.b   #$FF, r4h
        bne     fadd_return
        jmp     @ffp_clamp
fadd_carry_even:
        bclr    #7, r0l
        inc.b   r0h             ; into the exponent's upper bits
        rts
fadd_byte:
        mov.b   r3l, r2h        ; B's mantissa down a byte
        mov.b   r3h, r3l
        mov.b   r2l, r3h
        mov.b   #0, r2l
        add.b   #-8&$FF, r6l
        cmp.b   #8, r6l
        bhs     fadd_byte
        bra     fadd_bits
fadd_b_zero:
        mov.b   r4h, r4h
        bne     fadd_return
fadd_zero:
        sub.w   r0, r0
        sub.w   r1, r1
        rts
;;; The signs differ
fsub_sub:
        neg.b   r2h
        subx.b  r3l, r1l
        subx.b  r3h, r1h
        subx.b  r2l, r0l        ; Z only if all 32 bits are 0
        bmi     fadd_exponent
        beq     fadd_zero
fsub_norm:
        dec.b   r4h
        beq     fadd_zero       ; underflow
        shll.b  r2h
        rotxl.b r1l
        rotxl.b r1h
        rotxl.b r0l
        bpl     fsub_norm
;;; Pack the sign in R0H, the exponent R4H and the mantissa
        shll.b  r0l             ; the hidden bit off
        shll.b  r0h
        rotxr.b r4h
        rotxr.b r0l
        mov.b   r4h, r0h
        rts

;;; FMUL: R0:R1=R0:R1*R2:R3
;;; With a mantissa's bytes a2, a1 and a0 from the top, the product is
;;; a2:a1*b2:b1 plus (a2:a1*b0)>>8 and (a0*b2:b1)>>8.
ffp_fmul:
        cmp.w   r0, r2
        bne     fmul_general
        cmp.w   r1, r3
        bne     fmul_general
;;; A squared, positive. Its exponent is 2*Ea-127, or one more if the
;;; product has its top bit: Ea-64 in the exponent's upper bits, then the
;;; lowest is the opposite of the product's top bit.
        bld     #7, r0l
        rotxl.b r0h             ; A's exponent
        add.b   #-64&$FF, r0h
        bcc     fmul_zero
        cmp.b   #127, r0h
        bhs     fmul_square_clamp
        bset    #7, r0l
        mov.b   r1h, r5l
        mulxu   r1l, r5         ; a1*a0
        mov.b   r0l, r2l
        mulxu   r1l, r2         ; a2*a0
        add.b   r5h, r2l
        addx.b  #0, r2h         ; R2=(a2:a1*a0)>>8
        mov.b   r1h, r5l
        mulxu   r1h, r5         ; a1*a1
        mov.b   r0l, r6l
        mulxu   r1h, r6         ; a2*a1
        add.b   r2h, r6l
        addx.b  #0, r6h         ; R6:R2L=a2*a1:0+R2, to add twice
        mov.b   r0l, r4l
        mulxu   r0l, r4         ; a2*a2
        add.b   r2l, r5l
        addx.b  r6l, r5h
        addx.b  r6h, r4l
        addx.b  #0, r4h
        add.b   r2l, r5l
        addx.b  r6l, r5h
        addx.b  r6h, r4l
        addx.b  #0, r4h         ; R4:R5=the product
        bmi     fmul_square_high
        shll.b  r5l
        rotxl.b r5h
        rotxl.b r4l
        rotxl.b r4h             ; its hidden bit is the exponent's 1
fmul_square_pack:
        mov.b   r5h, r1l
        mov.b   r4l, r1h
        mov.b   r4h, r0l
        rts
fmul_square_high:
        inc.b   r0h
        bclr    #7, r4h
        bra     fmul_square_pack
fmul_square_clamp:
        mov.b   #0, r0h
        jmp     @ffp_clamp
fmul_zero:
        sub.w   r0, r0
        sub.w   r1, r1
        rts

fmul_general:
        mov.b   r0h, r4h
        xor.b   r2h, r4h        ; the sign
        bld     #7, r0l
        rotxl.b r0h             ; A's exponent
        beq     fmul_zero
        bld     #7, r2l
        rotxl.b r2h             ; B's exponent
        beq     fmul_zero
        add.b   r2h, r0h
        mov.b   r4h, r2h
        bcs     fmul_large
        add.b   #$80, r0h       ; R0H=Ea+Eb-128, the exponent-1
        bcc     fmul_low
fmul_product:
        bset    #7, r0l
        bset    #7, r2l
        mov.b   r1h, r5l
        mulxu   r3l, r5         ; a1*b0
        mov.b   r0l, r6l
        mulxu   r3l, r6         ; a2*b0
        add.b   r5h, r6l
        addx.b  #0, r6h         ; R6=(a2:a1*b0)>>8
        mov.b   r1l, r5l
        mulxu   r3h, r5         ; a0*b1
        mov.b   r1l, r4l
        mulxu   r2l, r4         ; a0*b2
        add.b   r5h, r4l
        addx.b  #0, r4h         ; R4=(a0*b2:b1)>>8
        mov.b   r1h, r5l
        mulxu   r3h, r5         ; a1*b1
        add.w   r6, r5
        mov.b   r0l, r6l
        mulxu   r2l, r6         ; a2*b2, which keeps C
        addx.b  #0, r6l
        addx.b  #0, r6h
        add.w   r4, r5
        addx.b  #0, r6l
        addx.b  #0, r6h
        mov.b   r0l, r4l
        mulxu   r3h, r4         ; a2*b1
        add.b   r4l, r5h
        addx.b  r4h, r6l
        addx.b  #0, r6h
        mov.b   r1h, r4l
        mulxu   r2l, r4         ; a1*b2
        add.b   r4l, r5h
        addx.b  r4h, r6l
        addx.b  #0, r6h         ; R6:R5=the product
        bmi     fmul_high
        inc.b   r0h
        shll.b  r5l
        rotxl.b r5h
        rotxl.b r6l
        rotxl.b r6h
        bra     fmul_pack
fmul_high:
        add.b   #2, r0h
fmul_pack:
        mov.b   r5h, r1l
        mov.b   r6l, r1h
        shll.b  r6h             ; the hidden bit off
        shll.b  r2h             ; the sign
        rotxr.b r0h
        rotxr.b r6h
        mov.b   r6h, r0l
        rts
fmul_large:
        add.b   #$80, r0h
        bcs     fmul_edge_high  ; 256 or more
        cmp.b   #253, r0h
        blo     fmul_product
fmul_edge_high:
        jmp     @fmul_edge
fmul_low:
        jmp     @fmul_edge_low

;;; Local Variables:
;;; mode: asm
;;; End:
;;; vim: set ft=asm et ts=4 sw=4:
