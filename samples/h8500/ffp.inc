;;; -*- mode: asm; mode: flyspell-prog; -*-

;;; Our own fast single-precision floating point, in the spirit of
;;; Motorola's MC68343 Fast Floating Point: IEEE single layout, but
;;; truncated results, no rounding modes, no infinities, NaNs or flags.
;;;
;;; A biased exponent of 0 is zero, whatever the mantissa. Results never
;;; have the exponent H'FF, and operands with it are out of range: a zero
;;; result is +0, an underflow +0, and an overflow the largest finite
;;; number of its sign. FMUL drops the product of the operands' low
;;; mantissa bytes, as FFP does.
;;;
;;; A and the result are in R0:R1, high word first, B in R2:R3; R2-R6
;;; are scratch, except in FCMP, which keeps every register. A mantissa
;;; "from bit 31" is the 24 bits with the hidden one at bit 15 of the
;;; high word and 8 more bits below. MULXU's destination is an even
;;; register: never R6, whose odd partner is SP.

;;; FSUB: R0:R1=R0:R1-R2:R3
        align   2
ffp_fsub:
        bnot.w  #15, r2
;;; FADD: R0:R1=R0:R1+R2:R3
;;; The mantissas stay where they are, 24 bits in Rn.B and the low word,
;;; the hidden bit set in place of the exponent's lowest bit; a
;;; subtraction keeps 8 more bits of B below them in R5.B.
ffp_fadd:
        mov.w   r0, r4
        shll.w  r4              ; R4=|A|'s high word<<1
        mov.w   r2, r5
        shll.w  r5              ; R5=|B|'s high word<<1
        cmp.w   r5, r4
        bhi     fadd_ordered
        blo     fadd_swap
        cmp.w   r3, r1
        bhs     fadd_ordered
fadd_swap:
        xch     r0, r2
        xch     r1, r3
        xch     r4, r5
fadd_ordered:                   ; |A|>=|B|
        cmp.w   #$100, r5
        blo     fadd_b_zero     ; B's exponent is 0
        swap    r4
        swap    r5
        sub.b   r5, r4          ; R4.B=exponent difference
        cmp.b   #25, r4
        bhs     fadd_return     ; B is below A's last bit
        mov.w   r0, r6
        and.w   #$FF80, r6      ; R6=A's sign and exponent in place
        mov.w   r0, r5
        xor.w   r2, r5          ; N: the signs differ
        bset.b  #7, r0          ; R0.B:R1=A's mantissa
        bset.b  #7, r2          ; R2.B:R3=B's mantissa
        bmi     fsub_align
;;; Same signs: add B's mantissa shifted down by R4.B
        tst.b   r4
        beq     fadd_add
        cmp.b   #8, r4
        bhs     fadd_byte
fadd_bit:
        shlr.b  r2
        rotxr.w r3
        add.b   #-1, r4
        bne     fadd_bit
fadd_add:
        add.w   r3, r1
        addx.b  r2, r0
        bcs     fadd_carry
fadd_pack:
        bclr.b  #7, r0
        or.b    r0, r6
        mov.w   r6, r0
        rts
fadd_carry:
        rotxr.b r0              ; the carry back in
        rotxr.w r1
        add.w   #1<<7, r6
        mov.w   r6, r5
        add.w   r5, r5          ; R5=the exponent from bit 8
        cmp.w   #$FF00, r5
        blo     fadd_pack
        bra     ffp_clamp       ; R0 keeps A's sign
fadd_byte:
        swap    r2
        swap    r3
        mov.b   r3, r2
        mov.w   r2, r3          ; B's mantissa down a byte
        clr.b   r2
        add.b   #-8, r4
        beq     fadd_add
        cmp.b   #8, r4
        bhs     fadd_byte
        bra     fadd_bit
fadd_b_zero:
        cmp.w   #$100, r4
        blo     ffp_zero        ; both are zero
fadd_return:
        rts
;;; Signs differ: subtract B's mantissa shifted down by R4.B
fsub_align:
        clr.w   r5              ; R5.B=B's bits below its mantissa
        tst.b   r4
        beq     fsub_sub
        cmp.b   #8, r4
        bhs     fsub_byte
fsub_bit:
        shlr.b  r2
        rotxr.w r3
        rotxr.b r5
        add.b   #-1, r4
        bne     fsub_bit
fsub_sub:
        neg.b   r5
        subx.w  r3, r1
        subx.b  r2, r0          ; Z only if all 32 bits are 0
        beq     ffp_zero
        bmi     fadd_pack
        shll.b  r5
        rotxl.w r1
        rotxl.b r0
        bpl     fsub_norm
        add.w   #-$80, r6
        mov.w   r6, r4
        add.w   r4, r4
        bne     fadd_pack
        bra     ffp_zero        ; underflow
;;; Two bits or more: R4=the bits shifted <<7
fsub_norm:
        mov.w   #1<<7, r4
        tst.b   r0
        bne     fsub_norm_bit
fsub_norm_byte:
        swap    r1              ; a byte up
        mov.b   r1, r0
        mov.b   r5, r1
        clr.b   r5
        add.w   #8<<7, r4
        tst.b   r0
        beq     fsub_norm_byte
        bmi     fsub_norm_done
fsub_norm_bit:
        add.w   #1<<7, r4
        shll.b  r5
        rotxl.w r1
        rotxl.b r0
        bpl     fsub_norm_bit
fsub_norm_done:
        mov.w   r6, r5
        and.w   #$7F80, r5      ; R5=the exponent<<7
        cmp.w   r4, r5
        bls     ffp_zero        ; underflow
        sub.w   r4, r6
        bra     fadd_pack
fsub_byte:
        mov.b   r3, r5
        swap    r2
        swap    r3
        mov.b   r3, r2
        mov.w   r2, r3          ; B's mantissa down a byte
        clr.b   r2
        add.b   #-8, r4
        beq     fsub_sub
        cmp.b   #8, r4
        bhs     fsub_byte
        bra     fsub_bit

;;; Pack R0:R1=mantissa from bit 31 with R6=sign at bit 8 and exponent
;;; 1-254.
ffp_pack:
        swap    r6
        rotr.w  r6              ; R6=sign and exponent in place
;;; Pack R0:R1=mantissa from bit 31 with R6=sign and exponent in place
pack_field:
        swap    r0
        mov.w   r0, r4          ; R4.B=bits 31-24
        swap    r1
        mov.b   r1, r0
        mov.w   r0, r1          ; R1=bits 23-8
        bclr.b  #7, r4          ; the hidden bit off
        or.b    r4, r6
        mov.w   r6, r0
        rts
;;; The largest number of R6's sign at bit 8
ffp_clamp6:
        swap    r6
        rotr.w  r6
        mov.w   r6, r0
;;; The largest number of R0's sign
ffp_clamp:
        or.w    #$7FFF, r0
        bclr.w  #7, r0          ; exponent H'FE
        mov.w   #$FFFF, r1
        rts
ffp_zero:
        clr.w   r0
        clr.w   r1
        rts

;;; FMUL: R0:R1=R0:R1*R2:R3
;;; Each 24-bit mantissa is H, its top 16 bits, and L, its low 8; the
;;; product is H1*H2 plus (H1*L2)>>8 and (L1*H2)>>8. R6 holds the sign
;;; and the exponent-2 in place: the hidden bit adds 1 back.
        align   2
ffp_fmul:
        mov.w   r0, r4
        and.w   #$7F80, r4      ; R4=A's exponent<<7
        beq     ffp_zero
        cmp.w   r0, r2
        bne     fmul_general
        cmp.w   r1, r3
        bne     fmul_general
;;; A squared: H*H plus 2*((H*L)>>8), positive
        add.w   r4, r4
        sub.w   #128<<7, r4     ; R4=(exponent-2)<<7 if H*H>=2^31
        cmp.w   #252<<7, r4
        bhi     fmul_edge
        mov.w   r4, r6
        bset.b  #7, r0
        swap    r0
        swap    r1
        mov.b   r1, r0          ; R0=H
        mov.w   r1, r2
        clr.b   r2              ; R2=L<<8
        mulxu.w r0, r2          ; R2=(H*L)>>8
        mov.w   r0, r1
        mulxu.w r1, r0          ; R0:R1=H*H
        clr.w   r3
        add.w   r2, r1
        addx.w  r3, r0
        add.w   r2, r1
        addx.w  r3, r0
        bpl     fmul_square_shift
;;; Pack R0:R1=the product from bit 31 with R6, one exponent up
        add.w   #1<<7, r6
        swap    r1
        swap    r0
        mov.w   r0, r4
        mov.b   r1, r4          ; R4=bits 23-8
        extu.b  r0              ; R0=bits 31-24
        add.w   r6, r0
        mov.w   r4, r1
        rts
fmul_square_shift:
        shll.w  r1
        rotxl.w r0
        swap    r1
        swap    r0
        mov.w   r0, r4
        mov.b   r1, r4
        extu.b  r0
        add.w   r6, r0
        mov.w   r4, r1
        rts
fmul_general:
        mov.w   r2, r5
        and.w   #$7F80, r5      ; R5=B's exponent<<7
        beq     ffp_zero
        add.w   r5, r4
        sub.w   #128<<7, r4     ; R4=(exponent-2)<<7 if H1*H2>=2^31
        cmp.w   #252<<7, r4
        bhi     fmul_edge
        mov.w   r0, r6
        xor.w   r2, r6
        and.w   #$8000, r6
        or.w    r4, r6          ; R6=sign and exponent-2 in place
        bset.b  #7, r0
        swap    r0
        swap    r1
        mov.b   r1, r0          ; R0=H1
        mov.w   r1, r4
        clr.b   r4              ; R4=L1<<8
        mov.w   r2, r1
        bset.b  #7, r1
        swap    r1
        swap    r3
        mov.b   r3, r1          ; R1=H2
        mov.w   r3, r2
        clr.b   r2              ; R2=L2<<8
        mulxu.w r0, r2          ; R2=(H1*L2)>>8
        mulxu.w r1, r4          ; R4=(L1*H2)>>8
        mulxu.w r1, r0          ; R0:R1=H1*H2
        clr.w   r3
        add.w   r2, r1
        addx.w  r3, r0
        add.w   r4, r1
        addx.w  r3, r0
        bpl     fmul_general_shift
        add.w   #1<<7, r6
        swap    r1
        swap    r0
        mov.w   r0, r4
        mov.b   r1, r4
        extu.b  r0
        add.w   r6, r0
        mov.w   r4, r1
        rts
fmul_general_shift:
        shll.w  r1
        rotxl.w r0
        swap    r1
        swap    r0
        mov.w   r0, r4
        mov.b   r1, r4
        extu.b  r0
        add.w   r6, r0
        mov.w   r4, r1
        rts
;;; The exponent, R4=(exponent-2)<<7 if the product is from bit 31, is
;;; out of 2-254. Below 1 is zero, above 255 the largest number. 1 and
;;; 255 depend on the product: do it with A's exponent moved to make 129
;;; and move the result's back.
fmul_edge:
        add.w   #2<<7, r4
        cmp.w   #$C000, r4
        bhs     ffp_zero        ; negative
        cmp.w   #1<<7, r4
        blo     ffp_zero
        bhi     fmul_edge_high
fmul_edge_move:
        mov.w   #129<<7, r5
        sub.w   r4, r5          ; R5=the move
        add.w   r5, r0
        mov.w   r5, @-sp
        bsr     ffp_fmul
        mov.w   @sp+, r5
        sub.w   r5, r0
        mov.w   r0, r4
        and.w   #$7F80, r4
        beq     ffp_zero
        cmp.w   #$7F80, r4
        beq     ffp_clamp
        rts
fmul_edge_high:
        cmp.w   #255<<7, r4
        beq     fmul_edge_move
        xor.w   r2, r0
        bra     ffp_clamp

;;; FDIV: R0:R1=R0:R1/R2:R3; a zero B gives the largest number of the
;;; sign. The 24-bit quotient of the mantissas, A's shifted up 23, one
;;; bit a step.
        align   2
ffp_fdiv:
        mov.w   r0, r6
        xor.w   r2, r6
        and.w   #$8000, r6      ; R6=the sign
        mov.w   r2, r5
        and.w   #$7F80, r5      ; R5=B's exponent<<7
        bne     fdiv_nonzero
        mov.w   r6, r0
        bra     ffp_clamp
fdiv_nonzero:
        mov.w   r0, r4
        and.w   #$7F80, r4      ; R4=A's exponent<<7
        beq     ffp_zero
        sub.w   r5, r4
        add.w   #127<<7, r4     ; R4=exponent<<7 if A's mantissa>=B's
        bset.b  #7, r0
        extu.b  r0              ; R0:R1=A's mantissa
        bset.b  #7, r2
        extu.b  r2              ; R2:R3=B's mantissa
        cmp.w   r2, r0
        bhi     fdiv_divide
        blo     fdiv_shift
        cmp.w   r3, r1
        bhs     fdiv_divide
fdiv_shift:
        shll.w  r1
        rotxl.w r0
        add.w   #-$80, r4
fdiv_divide:
        stm     (r4, r6), @-sp  ; the exponent and the sign
        clr.w   r4
        clr.w   r5              ; R4:R5=quotient
        mov.w   #23, r6
fdiv_bit:
        shll.w  r5
        rotxl.w r4
        cmp.w   r2, r0
        bhi     fdiv_sub
        blo     fdiv_next
        cmp.w   r3, r1
        blo     fdiv_next
fdiv_sub:
        sub.w   r3, r1
        subx.w  r2, r0
        bset.b  #0, r5
fdiv_next:
        shll.w  r1
        rotxl.w r0
        scb/f   r6, fdiv_bit
        mov.w   r4, r0
        swap    r0
        swap    r5
        mov.b   r5, r0
        mov.w   r5, r1
        clr.b   r1              ; R0:R1=quotient from bit 31
        ldm     @sp+, (r4, r6)
        cmp.w   #$C000, r4
        bhs     ffp_zero        ; negative
        cmp.w   #1<<7, r4
        blo     ffp_zero
        cmp.w   #254<<7, r4
        bls     fdiv_pack
        mov.w   r6, r0
        bra     ffp_clamp
fdiv_pack:
        or.w    r4, r6
        bra     pack_field

;;; FCMP: compare R0:R1 with R2:R3, the flags as a signed compare of two
;;; longs; keeps every register
        align   2
ffp_fcmp:
        cmp.w   #$0080, r2
        blt     fcmp_slow       ; B is negative or zero
        cmp.w   r2, r0          ; A in order against a positive B
        bne     fcmp_return
fcmp_low:
        cmp.w   r3, r1
        beq     fcmp_return
        bhs     fcmp_greater
        ldc.b   #CCR_N, ccr     ; less
fcmp_return:
        rts
fcmp_greater:
        ldc.b   #0, ccr
        rts
;;; Both as longs that compare in order: zero, or a negative's magnitude
;;; negated.
fcmp_slow:
        stm     (r0-r3), @-sp
        bsr     fcmp_key
        xch     r0, r2
        xch     r1, r3
        bsr     fcmp_key
        xch     r0, r2
        xch     r1, r3
        cmp.w   r2, r0
        bne     fcmp_slow_return
        cmp.w   r3, r1
        beq     fcmp_slow_return
        bhs     fcmp_slow_greater
        ldm     @sp+, (r0-r3)   ; keeps the flags
        ldc.b   #CCR_N, ccr
        rts
fcmp_slow_greater:
        ldm     @sp+, (r0-r3)
        ldc.b   #0, ccr
        rts
fcmp_slow_return:
        ldm     @sp+, (r0-r3)
        rts
;;; R0:R1=the long R0:R1 compares as
fcmp_key:
        cmp.w   #$0080, r0
        blo     fcmp_key_zero   ; positive, exponent 0
        cmp.w   #$8000, r0
        blo     fcmp_key_return ; positive
        bclr.w  #15, r0
        cmp.w   #$0080, r0
        blo     fcmp_key_zero   ; negative, exponent 0
        not.w   r0
        neg.w   r1
        bne     fcmp_key_return
        add.w   #1, r0
fcmp_key_return:
        rts
fcmp_key_zero:
        clr.w   r0
        clr.w   r1
        rts

;;; FLTI: R0:R1=float(R1)
        align   2
ffp_flti:
        mov.w   r1, r0
        beq     ffp_zero
        clr.w   r1
        mov.w   #126+16, r6     ; exponent if bit 31 is the top one
        tst.w   r0
        bpl     flt_byte
        neg.w   r0
        bset.w  #8, r6
        bra     flt_byte
;;; FLTL: R0:R1=float(R0:R1), truncated
        align   2
ffp_fltl:
        mov.w   #126+32, r6
        tst.w   r0
        bpl     fltl_positive
        bset.w  #8, r6
        not.w   r0
        neg.w   r1
        bne     fltl_positive
        add.w   #1, r0
fltl_positive:
        tst.w   r0
        bne     flt_byte
        mov.w   r1, r0          ; the low word up
        beq     ffp_zero
        clr.w   r1
        add.b   #-16, r6
flt_byte:
        cmp.w   #$100, r0
        bhs     flt_bit
        swap    r0
        swap    r1
        mov.b   r1, r0
        clr.b   r1
        add.b   #-8, r6
flt_bit:
        tst.w   r0
        bmi     ffp_pack
flt_shift:
        add.b   #-1, r6
        shll.w  r1
        rotxl.w r0
        bpl     flt_shift
        bra     ffp_pack

;;; FIXI: R1=int(R0:R1), R0 its sign extension; truncated toward zero;
;;; out of range gives H'7FFF or -H'8000
        align   2
ffp_fixi:
        mov.w   r0, r4
        shll.w  r4
        swap    r4
        extu.b  r4              ; R4=exponent
        sub.w   #127, r4
        blo     ffp_zero        ; below 1
        cmp.w   #15, r4
        bhs     fixi_clamp
        neg.w   r4
        add.w   #15, r4         ; R4=shift 1-15
        mov.w   r0, r2
        bset.b  #7, r2
        swap    r2
        swap    r1
        mov.b   r1, r2          ; R2=the mantissa's top 16 bits
        cmp.b   #8, r4
        blo     fixi_bit
        swap    r2
        extu.b  r2              ; a byte down
        add.b   #-8, r4
        beq     fixi_sign
fixi_bit:
        shlr.w  r2
        add.b   #-1, r4
        bne     fixi_bit
fixi_sign:
        mov.w   r2, r1
        tst.w   r0
        bpl     fixi_positive
        neg.w   r1
fixi_positive:
        clr.w   r0
        tst.w   r1
        bpl     fixi_return
        not.w   r0              ; R0=R1's sign
fixi_return:
        rts
fixi_clamp:
        tst.w   r0
        bmi     fixi_negative
        clr.w   r0
        mov.w   #$7FFF, r1
        rts
fixi_negative:
        mov.w   #-1, r0
        mov.w   #$8000, r1
        rts

;;; FIXL: R0:R1=int(R0:R1), truncated toward zero; out of range gives
;;; H'7FFFFFFF or H'80000000
        align   2
ffp_fixl:
        mov.w   r0, r4
        shll.w  r4
        swap    r4
        extu.b  r4              ; R4=exponent
        sub.w   #127, r4
        blo     ffp_zero        ; below 1
        cmp.w   #31, r4
        bhs     fixl_clamp
        neg.w   r4
        add.w   #31, r4         ; R4=shift 1-31
        mov.w   r0, r6          ; R6=the sign
        bset.b  #7, r0
        swap    r0
        swap    r1
        mov.b   r1, r0
        clr.b   r1              ; R0:R1=mantissa from bit 31
        cmp.w   #16, r4
        blo     fixl_shift
        mov.w   r0, r1          ; the high word down
        clr.w   r0
        add.w   #-16, r4
        beq     fixl_sign
fixl_shift:
        cmp.b   #8, r4
        blo     fixl_bit
        swap    r0
        swap    r1
        mov.w   r0, r3
        mov.b   r1, r3
        mov.w   r3, r1
        extu.b  r0              ; R0:R1 a byte down
        add.b   #-8, r4
        beq     fixl_sign
fixl_bit:
        shlr.w  r0
        rotxr.w r1
        add.b   #-1, r4
        bne     fixl_bit
fixl_sign:
        tst.w   r6
        bpl     fixl_return
        not.w   r0
        neg.w   r1
        bne     fixl_return
        add.w   #1, r0
fixl_return:
        rts
fixl_clamp:
        tst.w   r0
        bmi     fixl_negative
        mov.w   #$7FFF, r0
        mov.w   #$FFFF, r1
        rts
fixl_negative:
        mov.w   #$8000, r0
        clr.w   r1
        rts
