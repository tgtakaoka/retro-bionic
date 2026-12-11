;;; -*- mode: asm; mode: flyspell-prog; -*-

;;; Floating point in the format and calling convention of RCA's
;;; CDP18S827 Floating-Point Arithmetic Subroutines (manual MPM-207, May
;;; 1978). RCA's code shipped only on a diskette that isn't online;
;;; these are our own routines for what fmandel needs: FADD, FSUB, FMPY,
;;; and FFLT, which RCA's package doesn't have.
;;;
;;; A number is an 8-bit two's-complement exponent over a 24-bit
;;; two's-complement mantissa with its radix point right of the sign
;;; bit, normalized so the top two mantissa bits differ; zero is four
;;; zero bytes. Operand #1 and the result are in R(MQ);R(AC), the
;;; exponent in R(MQ).1. Operand #2 is in memory at R(MA), the exponent
;;; byte first, then the mantissa from its most significant byte. DF=1
;;; tells overflow or underflow. Results are rounded to nearest.
;;;
;;; As MPM-207 allows, the registers are reassigned: MA=R12, MQ=R13,
;;; AC=R14, and R5-R11 are scratch (mpm207fp_entry.inc).
;;;
;;; The CDP1804A build: called by SCAL R4 and returning by SRET R4 with
;;; X=2, using RLDI, RLXA, RSXD, RNX and DBNZ.

;;; FADD: R(MQ);R(AC) += M(R(MA))
;;; FSUB: R(MQ);R(AC) -= M(R(MA))
;;; @param R(MA) the address of operand #2
;;; @return R(MQ);R(AC) the normalized result
;;; @return DF 1 if overflowed or underflowed
;;; @clobber R(MA) R5-R11 X
fsub:
        ldi     X'FF'
        lskp
fadd:
        ldi     0
        phi     R10             ; R10.1=FF to subtract
        ;; R9:R11=operand #2's mantissa<<7, R10.0=its exponent
        lda     fMA
        plo     R10
        ldn     fMA
        shl                     ; DF=sign
        lda     fMA
        shrc
        phi     R9
        lda     fMA
        shrc
        plo     R9
        ldn     fMA
        shrc
        phi     R11
        ldi     0
        shrc
        plo     R11
        ghi     R10
        bz      fadd_op1
        glo     R11             ; negate R9:R11
        sdi     0
        plo     R11
        ghi     R11
        sdbi    0
        phi     R11
        glo     R9
        sdbi    0
        plo     R9
        ghi     R9
        sdbi    0
        phi     R9
fadd_op1:
        ;; R7:R8=operand #1's mantissa<<7
        glo     fMQ
        shl                     ; DF=sign
        glo     fMQ
        shrc
        phi     R7
        ghi     fAC
        shrc
        plo     R7
        glo     fAC
        shrc
        phi     R8
        ldi     0
        shrc
        plo     R8
        ;; A zero operand takes the other's exponent
        ghi     R9
        bnz     fadd_zero1
        glo     R9
        bnz     fadd_zero1
        ghi     R11
        bnz     fadd_zero1
        glo     R11
        bnz     fadd_zero1
        ghi     fMQ
        plo     R10
fadd_zero1:
        ghi     R7
        bnz     fadd_exp
        glo     R7
        bnz     fadd_exp
        ghi     R8
        bnz     fadd_exp
        glo     R8
        bnz     fadd_exp
        glo     R10
        phi     fMQ
fadd_exp:
        ;; Compare exponents, offset by 80H to compare unsigned
        glo     R10
        xri     X'80'
        str     R2
        sex     R2
        ghi     fMQ
        xri     X'80'
        sm                      ; D=exponent #1-exponent #2
        bnf     fadd_big2
        phi     R10             ; R10.1=the difference
        ghi     fMQ
        plo     R10             ; R10.0=the larger exponent
        ;; operand #1 is the larger: store it, align operand #2
        rldi    fMA, fw_big+3
        sex     fMA
        rsxd    R8
        rsxd    R7
        sex     R7
        rnx     R9
        sex     R8
        rnx     R11             ; R7:R8=R9:R11
        br      fadd_align
fadd_big2:
        sdi     0
        phi     R10             ; R10.1=the difference
        ;; operand #2 is the larger: store it, align operand #1
        rldi    fMA, fw_big+3
        sex     fMA
        rsxd    R11
        rsxd    R9
fadd_align:
        ;; Shift R7:R8 right by R10.1
        ghi     R10
        smi     31
        bdf     fadd_tiny       ; nothing would be left
fadd_bytes:
        ghi     R10
        smi     8
        bnf     fadd_bits
        phi     R10
        ghi     R8
        plo     R8
        glo     R7
        phi     R8
        ghi     R7
        plo     R7
        xri     X'80'
        shl
        ldi     0
        smbi    0               ; the sign extension
        phi     R7
        br      fadd_bytes
fadd_bits:
        ghi     R10
        bz      fadd_sum
        plo     R5
        ldi     0
        phi     R5              ; R5=bits to shift
fadd_bit:
        ghi     R7
        shl                     ; DF=sign
        ghi     R7
        shrc
        phi     R7
        glo     R7
        shrc
        plo     R7
        ghi     R8
        shrc
        phi     R8
        glo     R8
        shrc
        plo     R8
        dbnz    R5, fadd_bit
        br      fadd_sum
fadd_tiny:
        ldi     0
        phi     R7
        plo     R7
        phi     R8
        plo     R8
fadd_sum:
        ;; R7:R8+=fw_big
        rldi    fMA, fw_big+3
        sex     fMA
        glo     R8
        add
        plo     R8
        dec     fMA
        ghi     R8
        adc
        phi     R8
        dec     fMA
        glo     R7
        adc
        plo     R7
        dec     fMA
        ghi     R7
        adc
        phi     R7
        ;; R10=the larger exponent+1, sign extended
        glo     R10
        xri     X'80'
        shl
        ldi     0
        smbi    0
        phi     R10
        inc     R10
        br      f_norm

;;; FMPY: R(MQ);R(AC) *= M(R(MA))
;;; @param R(MA) the address of operand #2
;;; @return R(MQ);R(AC) the normalized product
;;; @return DF 1 if overflowed or underflowed
;;; @clobber R(MA) R5-R11 X
fmpy:
        ;; R10=exponent #1+exponent #2+1, from the sum of both
        ;; offset by 80H
        sex     R2
        ldn     fMA
        xri     X'80'
        str     R2
        ghi     fMQ
        xri     X'80'
        add
        plo     R10
        ldi     0
        adci    X'FF'
        phi     R10
        inc     R10
        ;; R9.1=the product's sign
        inc     fMA
        ldn     fMA
        str     R2
        glo     fMQ
        xor
        ani     X'80'
        phi     R9
        ;; fw_mcand=|mantissa #2|
        sex     fMA
        rlxa    R7
        ldn     fMA
        plo     R8
        ghi     R7
        shl
        bnf     fmpy_pos2
        glo     R8
        sdi     0
        plo     R8
        glo     R7
        sdbi    0
        plo     R7
        ghi     R7
        sdbi    0
        phi     R7
fmpy_pos2:
        ghi     R7
        bnz     fmpy_nz2
        glo     R7
        bnz     fmpy_nz2
        glo     R8
        bz      f_zero
fmpy_nz2:
        rldi    fMA, fw_mcand+2
        sex     fMA
        glo     R8
        stxd
        rsxd    R7
        rldi    fMA, fw_mcand+2
        ;; R(MQ).0;R(AC)=|mantissa #1|, the multiplier
        glo     fMQ
        shl
        bnf     fmpy_pos1
        glo     fAC
        sdi     0
        plo     fAC
        ghi     fAC
        sdbi    0
        phi     fAC
        glo     fMQ
        sdbi    0
        plo     fMQ
fmpy_pos1:
        glo     fMQ
        bnz     fmpy_nz1
        ghi     fAC
        bnz     fmpy_nz1
        glo     fAC
        bz      f_zero
fmpy_nz1:
        ;; R7:R8=the top 32 bits of the 48-bit product: for each
        ;; multiplier bit from the lowest, add the multiplicand to
        ;; R7:R8.1 if it's 1, then shift R7:R8 right
        rldi    R7, 0
        rldi    R8, 0
        rldi    R6, 3           ; R6=multiplier bytes to go
        ldi     0
        phi     R5
        sex     fMA
fmpy_byte:
        glo     fAC
        plo     R9              ; R9.0=the multiplier byte
        ghi     fAC
        plo     fAC
        glo     fMQ
        phi     fAC
        ldi     8
        plo     R5              ; R5=bits to go
fmpy_bit:
        glo     R9
        shr
        plo     R9
        bnf     fmpy_shift      ; DF=0 to shift in
        ghi     R8
        add
        phi     R8
        dec     fMA
        glo     R7
        adc
        plo     R7
        dec     fMA
        ghi     R7
        adc
        phi     R7              ; DF=carry to shift in
        inc     fMA
        inc     fMA
fmpy_shift:
        ghi     R7
        shrc
        phi     R7
        glo     R7
        shrc
        plo     R7
        ghi     R8
        shrc
        phi     R8
        glo     R8
        shrc
        plo     R8
        dbnz    R5, fmpy_bit
        dbnz    R6, fmpy_byte
        ;; Apply the sign
        ghi     R9
        bz      f_norm
        glo     R8
        sdi     0
        plo     R8
        ghi     R8
        sdbi    0
        phi     R8
        glo     R7
        sdbi    0
        plo     R7
        ghi     R7
        sdbi    0
        phi     R7
        br      f_norm

;;; FFLT: R(MQ);R(AC)=R7 as a 16-bit signed integer; not in MPM-207
;;; @param R7 an integer
;;; @return R(MQ);R(AC) the normalized number
;;; @clobber R(MA) R5-R11 X
fflt:
        rldi    R8, 0
        rldi    R10, 15
        ;; falls through to f_norm

;;; Normalize, round and return R7:R8 * 2**(R10-31) in R(MQ);R(AC)
;;; @param R7:R8 a 32-bit two's-complement fraction
;;; @param R10 its exponent, 16-bit signed
f_norm:
        ghi     R7
        bnz     f_norm_byte
        glo     R7
        bnz     f_norm_byte
        ghi     R8
        bnz     f_norm_byte
        glo     R8
        bz      f_zero
f_norm_byte:
        ;; Shift left a byte while the top 9 bits are the same
        ghi     R7
        bz      f_norm_byte0
        xri     X'FF'
        bnz     f_norm_bit
        glo     R7
        shl
        bnf     f_norm_bit
        br      f_norm_byte8
f_norm_byte0:
        glo     R7
        shl
        bdf     f_norm_bit
f_norm_byte8:
        glo     R7
        phi     R7
        ghi     R8
        plo     R7
        glo     R8
        phi     R8
        ldi     0
        plo     R8
        glo     R10
        smi     8
        plo     R10
        ghi     R10
        smbi    0
        phi     R10
        br      f_norm_byte
f_norm_bit:
        ;; Shift left while the top two bits are the same
        ghi     R7
        ani     X'C0'
        bz      f_norm_shift
        xri     X'C0'
        bnz     f_norm_round
f_norm_shift:
        glo     R8
        shl
        plo     R8
        ghi     R8
        shlc
        phi     R8
        glo     R7
        shlc
        plo     R7
        ghi     R7
        shlc
        phi     R7
        dec     R10
        br      f_norm_bit
f_norm_round:
        ;; Round at R8.0's top bit; 7FFFFF rounds up to 400000 x 2
        ghi     R7
        xri     X'7F'
        bnz     f_norm_up
        glo     R7
        xri     X'FF'
        bnz     f_norm_up
        ghi     R8
        xri     X'FF'
        bnz     f_norm_up
        glo     R8
        shl
        bnf     f_norm_range
        ldi     X'40'
        phi     R7
        ldi     0
        plo     R7
        phi     R8
        inc     R10
        br      f_norm_range
f_norm_up:
        glo     R8
        adi     X'80'
        ghi     R8
        adci    0
        phi     R8
        glo     R7
        adci    0
        plo     R7
        ghi     R7
        adci    0
        phi     R7
        ;; A negative mantissa may have rounded to 11..., shift it
        ani     X'C0'
        xri     X'C0'
        bnz     f_norm_range
        ghi     R8
        shl
        phi     R8
        glo     R7
        shlc
        plo     R7
        ghi     R7
        shlc
        phi     R7
        dec     R10
f_norm_range:
        ;; -128<=R10<=127
        glo     R10
        shl
        ghi     R10
        adci    0
        bnz     f_norm_over
        glo     R10
        phi     fMQ
        ghi     R7
        plo     fMQ
        glo     R7
        phi     fAC
        ghi     R8
        plo     fAC
        adi     0               ; DF=0
        sex     R2
        sret    R4
f_norm_over:
        ghi     R10
        shl
        bdf     f_under
        ghi     R7
        shl
        bdf     f_over_neg
        ldi     X'7F'
        phi     fMQ
        plo     fMQ
        ldi     X'FF'
        br      f_over
f_over_neg:
        ldi     X'7F'
        phi     fMQ
        ldi     X'80'
        plo     fMQ
        ldi     0
f_over:
        phi     fAC
        plo     fAC
        ldi     1
        shr                     ; DF=1
        sex     R2
        sret    R4
f_under:
        ldi     1
        lskp
f_zero:
        ldi     0
        shr                     ; DF
        ldi     0
        phi     fMQ
        plo     fMQ
        phi     fAC
        plo     fAC
        sex     R2
        sret    R4

fw_big:
        dc      0, 0, 0, 0      ; the larger addend
fw_mcand:
        dc      0, 0, 0         ; |multiplicand|
