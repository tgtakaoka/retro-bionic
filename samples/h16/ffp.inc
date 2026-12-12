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
;;; A and the result are in R0, B in R1; R2-R7 are scratch, except in
;;; FCMP, which keeps every register.

;;; FSUB: R0=R0-R1
ffp_fsub:
        bnot.l  #31, r1
;;; FADD: R0=R0+R1
ffp_fadd:
        mov.l   r0, r2
        add.l   r2, r2          ; R2=|A|<<1
        mov.l   r1, r3
        add.l   r3, r3          ; R3=|B|<<1
        cmp.l   r3, r2
        bcc.b   fadd_ordered    ; |A|>=|B|
        xch     r0, r1
        xch     r2, r3
fadd_ordered:
        shlr.l  #24, r3         ; R3=exponent of B
        beq.b   fadd_b_zero
        shlr.l  #24, r2         ; R2=exponent of A
        mov.l   r2, r4
        sub.l   r3, r4          ; R4=exponent difference
        cmp.l   #25, r4
        bcc.b   fadd_return     ; B is below A's last bit
        sub.l   #1, r2          ; R2=exponent-1, as ffp_pack takes it
        mov.l   r0, r5
        shll.l  #8, r5
        bset.l  #31, r5         ; R5=A's mantissa from bit 31
        mov.l   r1, r6
        shll.l  #8, r6
        bset.l  #31, r6
        shlr.l  r4, r6          ; R6=B's, aligned to A's
        xor.l   r0, r1          ; bit 31: the signs differ
        bmi.b   fadd_sub
        add.l   r6, r5
        bcc.b   pack_ok
        rotxr.l #1, r5          ; the carry back in
        add.l   #1, r2
        bra.b   ffp_pack
fadd_sub:
        sub.l   r6, r5
        beq.b   ffp_zero
        bmi.b   pack_ok
fadd_norm:
        sub.l   #1, r2
        add.l   r5, r5
        bpl.b   fadd_norm
;;; Pack R0's sign, R2=exponent-1 and R5=mantissa from bit 31.
ffp_pack:
        cmp.l   #253, r2
        bhi.b   pack_range
pack_ok:
        shll.l  #23, r2
        shlr.l  #8, r5
        add.l   r5, r2          ; the hidden bit makes the exponent
        tst.l   r0
        bmi.b   pack_negative
        mov.l   r2, r0
        rts
pack_negative:
        bset.l  #31, r2
        mov.l   r2, r0
        rts
pack_range:
        tst.l   r2
        bmi.b   ffp_zero        ; underflow
;;; The largest number of R0's sign
ffp_clamp:
        add.l   r0, r0          ; CX=sign
        mov.l   #$FEFFFFFF, r0
        rotxr.l #1, r0
        rts
fadd_b_zero:
        shlr.l  #24, r2
        beq.b   ffp_zero        ; both are zero
fadd_return:
        rts
ffp_zero:
        mov.l   #0, r0
        rts

;;; FMUL: R0=R0*R1
;;; Each 24-bit mantissa is H, its top 16 bits, and L, its low 8; the
;;; product is H1*H2 plus (H1*L2)>>8 and (L1*H2)>>8.
ffp_fmul:
        mov.l   r0, r2
        add.l   r2, r2
        shlr.l  #24, r2         ; R2=exponent of A
        beq.b   ffp_zero
        cmp.l   r0, r1
        bne.b   fmul_general
;;; A squared: H*H and 2*((H*L)>>8)
fmul_square:
        add.l   r2, r2
        sub.l   #127, r2        ; R2=exponent-1 if H*H>=2^31
        mov.l   r0, r5
        shlr.l  #8, r5
        bset.w  #15, r5         ; R5.W=H
        mov.l   r0, r6
        extu.w  r6              ; R6.W=L
        mulxu.w r5, r6          ; R6=H*L
        shlr.l  #8, r6
        add.l   r6, r6
        mulxu.w r5, r5          ; R5=H*H
        mov.l   #0, r0          ; positive
fmul_add:
        add.l   r6, r5
        bmi.b   ffp_pack        ; the product from bit 31
        add.l   r5, r5
        sub.l   #1, r2
        bra.b   ffp_pack
fmul_general:
        mov.l   r1, r3
        add.l   r3, r3
        shlr.l  #24, r3         ; R3=exponent of B
        beq.b   ffp_zero
        add.l   r3, r2
        sub.l   #127, r2        ; R2=exponent-1 if H1*H2>=2^31
        mov.l   r0, r5
        shlr.l  #8, r5
        bset.w  #15, r5         ; R5.W=H1
        mov.l   r1, r4
        shlr.l  #8, r4
        bset.w  #15, r4         ; R4.W=H2
        mov.l   r1, r6
        extu.w  r6              ; R6.W=L2
        mulxu.w r5, r6          ; R6=H1*L2
        mov.l   r0, r3
        extu.w  r3              ; R3.W=L1
        mulxu.w r4, r3          ; R3=L1*H2
        shlr.l  #8, r6
        shlr.l  #8, r3
        add.l   r3, r6
        mulxu.w r4, r5          ; R5=H1*H2
        xor.l   r1, r0          ; bit 31: the sign
        bra.b   fmul_add

;;; FDIV: R0=R0/R1; a zero R1 gives the largest number of the sign
;;; The 24-bit quotient of the mantissas, A's shifted up 23, one bit a
;;; step.
ffp_fdiv:
        mov.l   r0, r2
        add.l   r2, r2
        shlr.l  #24, r2         ; R2=exponent of A
        mov.l   r1, r3
        add.l   r3, r3
        shlr.l  #24, r3         ; R3=exponent of B
        mov.l   r0, r4
        and.l   #$7FFFFF, r4
        bset.l  #23, r4         ; R4=A's mantissa
        mov.l   r1, r5
        and.l   #$7FFFFF, r5
        bset.l  #23, r5         ; R5=B's mantissa
        xor.l   r1, r0          ; bit 31: the sign
        tst.l   r3
        beq     ffp_clamp       ; division by zero
        tst.l   r2
        beq     ffp_zero
        sub.l   r3, r2
        add.l   #126, r2        ; R2=exponent-1 if A's mantissa>=B's
        cmp.l   r5, r4
        bcc.b   fdiv_divide
        add.l   r4, r4
        sub.l   #1, r2
fdiv_divide:
        mov.l   #0, r6          ; R6=quotient
        mov.l   #24, r3
fdiv_bit:
        add.l   r6, r6
        cmp.l   r5, r4
        bcs.b   fdiv_next
        sub.l   r5, r4
        add.l   #1, r6
fdiv_next:
        add.l   r4, r4
        sub.l   #1, r3
        bne.b   fdiv_bit
        shll.l  #8, r6
        mov.l   r6, r5
        bra     ffp_pack

;;; FCMP: compare R0 with R1, the flags as CMP.L R1,R0 of two longs
;;; leaves them; keeps every register
ffp_fcmp:
        cmp.l   #$800000, r1
        blt.b   fcmp_slow       ; B is negative or zero
        cmp.l   r1, r0          ; A in order against a positive B
        rts
;;; Both as longs that compare in order: zero, or a negative's magnitude
;;; negated.
fcmp_slow:
        stm.l   r2-r4, @-sp
        mov.l   r0, r2
        bsr.b   fcmp_key
        mov.l   r2, r3
        mov.l   r1, r2
        bsr.b   fcmp_key
        cmp.l   r2, r3
        ldm.l   @sp+, r2-r4     ; keeps the flags
        rts
;;; R2=the long R2 compares as; R4 is scratch
fcmp_key:
        mov.l   r2, r4
        add.l   r4, r4
        cmp.l   #$1000000, r4
        bcs.b   fcmp_key_zero   ; exponent 0
        tst.l   r2
        bpl.b   fcmp_key_return
        bclr.l  #31, r2
        neg.l   r2
fcmp_key_return:
        rts
fcmp_key_zero:
        mov.l   #0, r2
        rts

;;; FLTI: R0=float(R0.W)
ffp_flti:
        exts.l  r0
;;; FLTL: R0=float(R0), truncated
ffp_fltl:
        mov.l   r0, r5
        beq.b   fltl_return
        bpl.b   fltl_positive
        neg.l   r5
fltl_positive:
        mov.l   #157, r2        ; exponent-1 if bit 31 is the top one
        cmp.l   #$10000, r5
        bcc.b   fltl_byte
        swap.w  r5              ; the low word up
        sub.l   #16, r2
fltl_byte:
        cmp.l   #$1000000, r5
        bcc.b   fltl_bit
        shll.l  #8, r5
        sub.l   #8, r2
fltl_bit:
        tst.l   r5
        bmi     ffp_pack
fltl_shift:
        sub.l   #1, r2
        add.l   r5, r5
        bpl.b   fltl_shift
        bra     ffp_pack
fltl_return:
        rts

;;; FIXI: R0=int(R0) as a word, sign extended to the long; truncated
;;; toward zero; out of range gives H'7FFF or -H'8000
ffp_fixi:
        mov.l   r0, r2
        add.l   r2, r2
        shlr.l  #24, r2
        sub.l   #127, r2        ; R2=exponent-127
        blt     ffp_zero        ; below 1
        cmp.l   #15, r2
        bcs.b   fix_shift
        tst.l   r0
        bmi.b   fixi_negative
        mov.l   #$7FFF, r0
        rts
fixi_negative:
        mov.l   #-$8000, r0
        rts

;;; FIXL: R0=int(R0), truncated toward zero; out of range gives
;;; H'7FFFFFFF or H'80000000
ffp_fixl:
        mov.l   r0, r2
        add.l   r2, r2
        shlr.l  #24, r2
        sub.l   #127, r2        ; R2=exponent-127
        blt     ffp_zero        ; below 1
        cmp.l   #31, r2
        bcc.b   fixl_clamp
;;; R0 shifted down by 31-R2, its mantissa from bit 31, the sign applied
fix_shift:
        mov.l   r0, r3
        shll.l  #8, r3
        bset.l  #31, r3         ; R3=the mantissa from bit 31
        mov.l   #31, r4
        sub.l   r2, r4
        shlr.l  r4, r3
        tst.l   r0
        bpl.b   fix_positive
        neg.l   r3
fix_positive:
        mov.l   r3, r0
        rts
fixl_clamp:
        tst.l   r0
        bmi.b   fixl_negative
        mov.l   #$7FFFFFFF, r0
        rts
fixl_negative:
        mov.l   #$80000000, r0
        rts
