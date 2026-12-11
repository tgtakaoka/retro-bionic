;;; -*- mode: asm; mode: flyspell-prog; -*-

;;; Our own fast single-precision floating point, in the spirit of
;;; Motorola's MC68343 Fast Floating Point: IEEE single layout, but
;;; truncated results, no rounding modes, no infinities, NaNs or flags.
;;;
;;; A biased exponent of 0 is zero, whatever the mantissa. Results never
;;; have the exponent 0FFH, and operands with it are out of range: a zero
;;; result is +0, an underflow +0, and an overflow the largest finite
;;; number of its sign. FMUL drops the product of the operands' low
;;; mantissa bits, as FFP does.
;;;
;;; A and the result are in RR0, B in RR2; R0-R7 are scratch, except in
;;; FCMP, which keeps every register. The code only jumps relative, so
;;; the same routines run segmented on the Z8001 (ffp_entry.inc).

;;; FSUB: RR0=RR0-RR2
ffp_fsub:
        xor     r2, #8000H
;;; FADD: RR0=RR0+RR2
ffp_fadd:
        ldl     rr4, rr0
        addl    rr4, rr4        ; RH4=exponent of A
        ldl     rr6, rr2
        addl    rr6, rr6        ; RH6=exponent of B
        cpl     rr4, rr6
        jr      uge, fadd_ordered ; |A|>=|B|
        ex      r0, r2
        ex      r1, r3
        exb     rh4, rh6
fadd_ordered:
        testb   rh6
        jr      z, fadd_b_zero
        ldb     rl6, rh4
        subb    rl6, rh6        ; RL6=exponent difference
        cpb     rl6, #25
        jr      uge, fadd_return ; B is below A's last bit
        ldb     rh6, #0
        neg     r6              ; R6=-difference, the shift count
        ld      r7, r0          ; bit 15: the sign of the result
        ld      r5, r0
        xor     r5, r2          ; bit 15: the signs differ
;;; The mantissas, left aligned with the hidden bit
        ldb     rh0, rl0
        setb    rh0, #7
        ldb     rl0, rh1
        ldb     rh1, rl1
        ldb     rl1, #0
        ldb     rh2, rl2
        setb    rh2, #7
        ldb     rl2, rh3
        ldb     rh3, rl3
        ldb     rl3, #0
        sdll    rr2, r6         ; B aligned to A
        bit     r5, #15
        jr      nz, fadd_sub
        addl    rr0, rr2
        jr      nc, fadd_pack
        rrc     r0, #1          ; the carry back in
        rrc     r1, #1
        cpb     rh4, #0FEH
        jr      uge, fadd_over
        incb    rh4, #1
        jr      fadd_pack
fadd_sub:
        subl    rr0, rr2
        jr      z, fadd_zero
        jr      mi, fadd_pack
fadd_norm:
        decb    rh4, #1
        jr      z, fadd_zero
        addl    rr0, rr0
        jr      pl, fadd_norm
;;; RR0=mantissa from bit 31, RH4=exponent, bit 15 of R7=sign
fadd_pack:
        ldb     rl1, rh1
        ldb     rh1, rl0
        ldb     rh6, rh4
        ldb     rl6, #0
        rl      r7, #1          ; C=sign
        rrc     r6, #1          ; R6=sign|exponent<<7
        ldb     rl0, rh0
        resb    rl0, #7
        orb     rl0, rl6
        ldb     rh0, rh6
        ret
fadd_b_zero:
        testb   rh4
        jr      z, fadd_zero    ; both are zero
fadd_return:
        ret
fadd_over:
        jr      ffp_clamp
fadd_zero:
        jr      ffp_zero

;;; FMUL: RR0=RR0*RR2
;;; Each mantissa is H, its top 15 bits, and L, the low 9 bits shifted
;;; up 6, so MULT's signed products are those of positive numbers.
ffp_fmul:
        ld      r6, r0
        and     r6, #7F80H      ; R6=exponent of A<<7
        jr      z, ffp_zero
        cpl     rr0, rr2
        jr      eq, fmul_square
        ld      r7, r2
        and     r7, #7F80H
        jr      z, ffp_zero
        add     r6, r7
        sub     r6, #127*128    ; (exponent-1)<<7 if H1*H2>=2^29
        ld      r7, r0
        xor     r7, r2          ; bit 15: the sign of the result
        ldb     rh4, rl0
        setb    rh4, #7
        ldb     rl4, rh1
        ldb     rh5, rl1
        ldb     rl5, #0
        rr      r4, #1
        res     r4, #15         ; R4=H1
        rrc     r5, #2          ; R5=L1
        ldb     rh0, rl2
        setb    rh0, #7
        ldb     rl0, rh3
        ldb     rh1, rl3
        ldb     rl1, #0
        rr      r0, #1
        res     r0, #15         ; R0=H2
        rrc     r1, #2          ; R1=L2
        ld      r3, r1
        mult    rr2, r4         ; RR2=L2*H1
        ld      r1, r4
        mult    rr4, r0         ; RR4=L1*H2
        addl    rr2, rr4
        ld      r5, r0
        mult    rr4, r1         ; RR4=H1*H2
fmul_add:
        addl    rr2, rr2        ; R2=(L2*H1+L1*H2)>>15
        add     r5, r2
        jr      nc, fmul_sum
        inc     r4, #1
fmul_sum:
        addl    rr4, rr4
        addl    rr4, rr4
        jr      mi, fmul_norm   ; the product from bit 31
        addl    rr4, rr4
        sub     r6, #80H
fmul_norm:
        cp      r6, #253*128
        jr      ugt, fmul_range
        ldb     rl1, rh5
        ldb     rh1, rl4
        ldb     rl0, rh4
        ldb     rh0, #0
        add     r0, r6          ; the hidden bit makes the exponent
        and     r7, #8000H
        or      r0, r7
        ret
;;; A squared: H*H and 2*L*H
fmul_square:
        add     r6, r6
        sub     r6, #127*128    ; (exponent-1)<<7 if H*H>=2^29
        ldk     r7, #0          ; positive
        ldb     rh4, rl0
        setb    rh4, #7
        ldb     rl4, rh1
        ldb     rh5, rl1
        ldb     rl5, #0
        rr      r4, #1
        res     r4, #15         ; R4=H
        rrc     r5, #2          ; R5=L
        ld      r3, r5
        mult    rr2, r4         ; RR2=L*H
        ld      r1, r4
        mult    rr0, r4         ; RR0=H*H
        ldl     rr4, rr0
        addl    rr2, rr2
        jr      fmul_add
fmul_range:
        cp      r6, #0C000H
        jr      uge, ffp_zero   ; underflow
;;; The largest number of the sign in bit 15 of R7
ffp_clamp:
        ld      r0, #7F7FH
        ld      r1, #0FFFFH
        test    r7
        ret     pl
        set     r0, #15
        ret

ffp_zero:
        subl    rr0, rr0
        ret

;;; FDIV: RR0=RR0/RR2; a zero RR2 gives the largest number of the sign
;;; The quotient of the 24-bit mantissas, the dividend shifted up 24.
ffp_fdiv:
        ld      r7, r0
        xor     r7, r2          ; bit 15: the sign of the result
        ld      r5, r2
        and     r5, #7F80H
        jr      z, ffp_clamp    ; division by zero
        ld      r6, r0
        and     r6, #7F80H
        jr      z, ffp_zero
        sub     r6, r5
        add     r6, #126*128    ; (exponent-1)<<7 if the quotient>=2^24
        ldb     rh2, #0
        setb    rl2, #7         ; RR2=B's mantissa
        ldb     rh5, rl0
        setb    rh5, #7
        ldb     rl5, rh1
        ld      r0, r6
        ldb     rh6, rl1
        ldb     rl6, #0
        ld      r1, r7
        ldk     r7, #0
        ldk     r4, #0          ; RQ4=A's mantissa<<24
        divl    rq4, rr2        ; RR6=quotient
        cp      r6, #100H
        jr      uge, fdiv_shift
        sub     r0, #80H
        jr      fdiv_norm
fdiv_shift:
        srll    rr6, #1
fdiv_norm:
        cp      r0, #253*128
        jr      ugt, fdiv_range
        add     r0, r6          ; the hidden bit makes the exponent
        and     r1, #8000H
        or      r0, r1
        ld      r1, r7
        ret
fdiv_range:
        ld      r7, r1
        cp      r0, #0BF00H
        jr      ult, ffp_clamp
        jr      ffp_zero

;;; FCMP: compare RR0 with RR2, the flags as CPL of two longs leaves
;;; them; keeps every register
ffp_fcmp:
        test    r0
        jr      mi, fcmp_slow
        test    r2
        jr      mi, fcmp_slow
        cp      r0, #80H
        jr      ult, fcmp_slow  ; A is zero
        cp      r2, #80H
        jr      ult, fcmp_slow  ; B is zero
        cpl     rr0, rr2        ; both positive
        ret
;;; Both as longs that compare in order: zero, or a negative's magnitude
;;; negated.
fcmp_slow:
        pushl   @sp, rr4
        pushl   @sp, rr6
        ldl     rr4, rr0
        ld      r6, r0
        and     r6, #7F80H
        jr      nz, fcmp_a_nonzero
        subl    rr4, rr4
        jr      fcmp_b
fcmp_a_nonzero:
        test    r4
        jr      pl, fcmp_b
        res     r4, #15
        com     r4
        com     r5
        addl    rr4, #1
fcmp_b:
        ld      r6, r2
        and     r6, #7F80H
        jr      nz, fcmp_b_nonzero
        subl    rr6, rr6
        jr      fcmp_compare
fcmp_b_nonzero:
        ldl     rr6, rr2
        test    r6
        jr      pl, fcmp_compare
        res     r6, #15
        com     r6
        com     r7
        addl    rr6, #1
fcmp_compare:
        cpl     rr4, rr6
        popl    rr6, @sp
        popl    rr4, @sp
        ret

;;; FLTI: RR0=float(R1)
ffp_flti:
        exts    rr0
;;; FLTL: RR0=float(RR0), truncated
ffp_fltl:
        ld      r7, r0          ; bit 15: the sign
        testl   rr0
        ret     z
        jr      pl, fltl_positive
        com     r0
        com     r1
        addl    rr0, #1
fltl_positive:
        ldb     rh6, #127+31    ; the exponent if bit 31 is the top one
        test    r0
        jr      nz, fltl_byte
        ld      r0, r1
        clr     r1
        subb    rh6, #16
fltl_byte:
        testb   rh0
        jr      nz, fltl_bit
        ldb     rh0, rl0
        ldb     rl0, rh1
        ldb     rh1, rl1
        ldb     rl1, #0
        subb    rh6, #8
fltl_bit:
        test    r0
        jr      mi, fltl_pack
        addl    rr0, rr0
        decb    rh6, #1
        jr      fltl_bit
fltl_pack:
        ldb     rl1, rh1        ; the mantissa truncated
        ldb     rh1, rl0
        ldb     rl6, #0
        rl      r7, #1          ; C=sign
        rrc     r6, #1          ; R6=sign|exponent<<7
        ldb     rl0, rh0
        resb    rl0, #7
        orb     rl0, rl6
        ldb     rh0, rh6
        ret

;;; FIXI: R1=int(RR0), truncated toward zero; out of range gives 7FFFH
;;; or 8000H
ffp_fixi:
        ld      r7, r0          ; bit 15: the sign
        ld      r6, r0
        add     r6, r6          ; RH6=exponent
        cpb     rh6, #127
        jr      ult, fixi_zero  ; below 1
        cpb     rh6, #127+15
        jr      uge, fixi_clamp
        ldb     rl1, rh1
        ldb     rh1, rl0
        setb    rh1, #7         ; R1=the mantissa's top 16 bits
        ldb     rl6, rh6
        subb    rl6, #127+15
        ldb     rh6, #0FFH      ; R6=exponent-142, the shift count
        sdl     r1, r6
        test    r7
        ret     pl
        neg     r1
        ret
fixi_zero:
        clr     r1
        ret
fixi_clamp:
        ld      r1, #7FFFH
        test    r7
        ret     pl
        inc     r1, #1
        ret

;;; FIXL: RR0=int(RR0), truncated toward zero; out of range gives
;;; 7FFFFFFFH or 80000000H
ffp_fixl:
        ld      r7, r0          ; bit 15: the sign
        ld      r6, r0
        add     r6, r6          ; RH6=exponent
        cpb     rh6, #127
        jr      ult, fixl_zero  ; below 1
        cpb     rh6, #127+31
        jr      uge, fixl_clamp
        ldb     rh0, rl0
        setb    rh0, #7
        ldb     rl0, rh1
        ldb     rh1, rl1
        ldb     rl1, #0         ; RR0=the mantissa from bit 31
        ldb     rl6, rh6
        subb    rl6, #127+31
        ldb     rh6, #0FFH      ; R6=exponent-158, the shift count
        sdll    rr0, r6
        test    r7
        ret     pl
        com     r0
        com     r1
        addl    rr0, #1
        ret
fixl_zero:
        subl    rr0, rr0
        ret
fixl_clamp:
        ld      r0, #7FFFH
        ld      r1, #0FFFFH
        test    r7
        ret     pl
        addl    rr0, #1
        ret
