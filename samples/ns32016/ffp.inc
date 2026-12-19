;;; -*- mode: asm; mode: flyspell-prog; -*-

;;; Our own fast single-precision floating point, in the spirit of
;;; Motorola's MC68343 Fast Floating Point: IEEE single layout, but
;;; truncated results, no rounding modes, no infinities, NaNs or flags.
;;;
;;; A biased exponent of 0 is zero, whatever the mantissa. Results never
;;; have the exponent 0xFF, and operands with it are out of range: a zero
;;; result is +0, an underflow +0, and an overflow the largest finite
;;; number of its sign.
;;;
;;; A and the result are in R0, B in R1; R2-R5 are scratch, except in
;;; FCMP, which keeps every register. R6 and R7 are kept.

;;; FSUB: R0=R0-R1
ffp_fsub:
        ibitd   31, r1
;;; FADD: R0=R0+R1
ffp_fadd:
        movd    r0, r2
        addd    r2, r2          ; R2=|A|<<1
        movd    r1, r3
        addd    r3, r3          ; R3=|B|<<1
        cmpd    r2, r3
        blo     fadd_swap
fadd_ordered:                   ; |A|>=|B|
        lshd    -24, r2         ; R2=exponent of A
        lshd    -24, r3
        cmpqd   0, r3
        beq     fadd_b_zero
        subd    r2, r3          ; R3=exponent of B-exponent of A
        cmpw    r3, -24
        blt     fadd_return     ; B is below A's last bit
        movd    r1, r5
        xord    r0, r5          ; bit 31: the signs differ
        movd    0x7FFFFF, r4    ; R4=the fraction's bits
        andd    r4, r1
        sbitd   23, r1          ; R1=B's mantissa
        cmpqd   0, r5
        bgt     fadd_sub
        lshd    r3, r1          ; aligned to A's
        movd    r0, r5
        andd    r4, r5
        addd    r1, r5          ; R5=the sum less A's hidden bit
        cmpd    r5, r4
        bhi     fadd_carry
        addd    r1, r0
fadd_return:
        ret     0
fadd_carry:
        cmpb    r2, -2
        beq     fadd_clamp      ; exponent 0xFF
        bicd    r4, r0
        addd    r4, r5
        addqd   1, r5           ; R5=the sum, of 25 bits
        lshd    -1, r5
        addd    r5, r0          ; the hidden bit makes the exponent up
        ret     0
fadd_clamp:
        ord     r4, r0
        ret     0
fadd_b_zero:
        cmpqd   0, r2
        beq     ffp_zero        ; both are zero
        ret     0
fadd_swap:
        movd    r0, r4
        movd    r1, r0
        movd    r4, r1
        movd    r2, r4
        movd    r3, r2
        movd    r4, r3
        br      fadd_ordered
;;; The mantissas from bit 31, so B's keeps 8 bits below A's last
fadd_sub:
        addr    8(r3), r3
        lshd    r3, r1
        movd    r0, r5
        sbitd   23, r5
        lshd    8, r5
        subd    r1, r5
        cmpqd   0, r5
        bgt     fadd_pack
        beq     ffp_zero
fadd_norm:
        addqd   -1, r2
        addd    r5, r5
        cmpqd   0, r5
        blt     fadd_norm
        cmpqd   0, r2
        bge     ffp_zero        ; underflow
fadd_pack:
        movd    r0, r3          ; R3=the sign
        movd    r5, r0
;;; Pack R3's sign, R2=exponent and R0=mantissa from bit 31.
ffp_pack:
        lshd    -8, r0
        addqd   -1, r2          ; the hidden bit makes it up
        lshd    23, r2
        addd    r2, r0
        cmpqd   0, r3
        bgt     pack_negative
        ret     0
pack_negative:
        sbitd   31, r0
        ret     0
ffp_zero:
        movqd   0, r0
        ret     0

;;; FMUL: R0=R0*R1
;;; A's mantissa from bit 31 times B's from bit 23 leaves the product's
;;; top 24 bits in the high long, 23 if it is below 2.
ffp_fmul:
        movd    0x7F800000, r3
        movd    r3, r5
        andd    r0, r3          ; R3=exponent of A, in place
        cmpqd   0, r3
        beq     ffp_zero
        movd    0x800000, r4    ; R4=the hidden bit
        cmpd    r0, r1
        bne     fmul_general
        movqd   0, r2           ; a square is positive
        addd    r3, r3
fmul_multiply:
        ord     r4, r0
        lshd    8, r0
        andd    0x7FFFFF, r1
        ord     r4, r1
        meid    r1, r0          ; R1:R0=the product
        subd    128<<23, r3     ; R3=exponent-1 if the product is below 2
        cmpd    r3, 253<<23
        bhs     fmul_range
fmul_pack:
        cmpd    r1, r4
        bhs     fmul_high
        addd    r0, r0
        addcd   r1, r1
        addd    r3, r1
        movd    r1, r0
        cmpqd   0, r2
        bgt     pack_negative
        ret     0
fmul_high:
        addd    r4, r3
        addd    r3, r1
        movd    r1, r0
        cmpqd   0, r2
        bgt     pack_negative
        ret     0
fmul_general:
        andd    r1, r5
        cmpqd   0, r5
        beq     ffp_zero
        movd    r0, r2
        xord    r1, r2          ; bit 31: the sign
        addd    r5, r3
        br      fmul_multiply
;;; R3 is out of 0..252: a product of 2 or more makes -1 good, one below
;;; 2 makes 253 good.
fmul_range:
        bne     fmul_not_253
        cmpd    r1, r4
        blo     fmul_pack
ffp_clamp:
        movd    0x7F7FFFFF, r0  ; the largest number of R2's sign
        cmpqd   0, r2
        bgt     pack_negative
        ret     0
fmul_not_253:
        cmpd    r3, -1<<23
        bne     fmul_far
        cmpd    r1, r4
        bhs     fmul_pack
        br      ffp_zero
fmul_far:
        cmpqd   0, r3
        bgt     fmul_negative
        br      ffp_clamp
fmul_negative:                  ; 256 and up look negative too
        cmpd    r3, 384<<23
        blo     ffp_clamp
        br      ffp_zero

;;; FDIV: R0=R0/R1; a zero R1 gives the largest number of the sign
ffp_fdiv:
        movd    r0, r2
        xord    r1, r2          ; bit 31: the sign
        movd    r0, r4
        addd    r4, r4
        lshd    -24, r4         ; R4=exponent of A
        movd    r1, r5
        addd    r5, r5
        lshd    -24, r5         ; R5=exponent of B
        cmpqd   0, r5
        beq     ffp_clamp       ; division by zero
        cmpqd   0, r4
        beq     ffp_zero
        subd    r5, r4          ; R4=exponent-127 if the quotient is 1 or more
        movd    r1, r3
        andd    0x7FFFFF, r3
        sbitd   23, r3          ; R3=B's mantissa
        andd    0x7FFFFF, r0
        sbitd   23, r0
        movd    r0, r1
        lshd    24, r0
        lshd    -8, r1          ; R1:R0=A's mantissa<<24
        deid    r3, r0          ; R1=the quotient, of 24 or 25 bits
        tbitd   24, r1
        bfs     fdiv_one
        addqd   -1, r4
        lshd    8, r1
        br      fdiv_pack
fdiv_one:
        lshd    7, r1
fdiv_pack:
        movd    r1, r0
        movd    r2, r3
        addr    127(r4), r2     ; R2=exponent
        cmpqd   0, r2
        bge     ffp_zero        ; underflow
        cmpd    r2, 254
        ble     ffp_pack
        movd    r3, r2
        br      ffp_clamp

;;; FCMP: compare R0 with R1, the flags as CMPD R0,R1 of two longs leaves
;;; them; keeps every register
ffp_fcmp:
        cmpd    r1, 0x800000
        blt     fcmp_slow       ; B is negative or zero
        cmpd    r0, r1          ; A in order against a positive B
        ret     0
;;; Both as longs that compare in order: zero, or a negative's magnitude
;;; negated.
fcmp_slow:
        save    [r0,r1,r2]
        bsr     fcmp_key
        movd    r0, r2
        movd    r1, r0
        bsr     fcmp_key
        cmpd    r2, r0
        restore [r0,r1,r2]      ; keeps the flags
        ret     0
;;; R0=the long R0 compares as
fcmp_key:
        cmpd    r0, 0x800000
        bge     fcmp_key_return
        cbitd   31, r0
        negd    r0, r0
        cmpd    r0, -0x800000
        ble     fcmp_key_return
        movqd   0, r0           ; exponent 0
fcmp_key_return:
        ret     0

;;; FLTI: R0=float(R0.W)
ffp_flti:
        movxwd  r0, r0
;;; FLTL: R0=float(R0), truncated
ffp_fltl:
        cmpqd   0, r0
        beq     fltl_return
        movd    r0, r3          ; R3=the sign
        absd    r0, r0
        movd    158, r2         ; exponent if bit 31 is the top one
        cmpd    r0, 0x10000
        bhs     fltl_byte
        lshd    16, r0
        subd    16, r2
fltl_byte:
        cmpd    r0, 0x1000000
        bhs     fltl_bit
        lshd    8, r0
        addqd   -8, r2
fltl_bit:
        cmpqd   0, r0
        bgt     ffp_pack
        addqd   -1, r2
        addd    r0, r0
        br      fltl_bit
fltl_return:
        ret     0

;;; FIXI: R0=int(R0) as a word, sign extended to the long; truncated
;;; toward zero; out of range gives 0x7FFF or -0x8000
ffp_fixi:
        movd    0x7FFF, r5
        movd    126+15, r4
        br      fix
;;; FIXL: R0=int(R0), truncated toward zero; out of range gives
;;; 0x7FFFFFFF or -0x80000000
ffp_fixl:
        movd    0x7FFFFFFF, r5
        movd    126+31, r4
;;; R5=the largest result, R4=the largest exponent
fix:
        movd    r0, r3          ; R3=the sign
        movd    r0, r2
        addd    r2, r2
        lshd    -24, r2         ; R2=exponent
        cmpd    r2, r4
        bgt     fix_clamp
        subd    158, r2         ; R2=-the shift down from bit 31
        cmpd    r2, -31
        blt     ffp_zero        ; below 1
        lshd    8, r0
        sbitd   31, r0
        lshd    r2, r0
        cmpqd   0, r3
        bgt     fix_negative
        ret     0
fix_negative:
        negd    r0, r0
        ret     0
fix_clamp:
        movd    r5, r0
        cmpqd   0, r3
        bgt     fix_lowest
        ret     0
fix_lowest:
        comd    r0, r0
        ret     0
