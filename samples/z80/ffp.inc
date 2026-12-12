;;; -*- mode: asm; mode: flyspell-prog; -*-

;;; Our own fast floating point, in the spirit of MC68343 FFP: single
;;; precision in the IEEE layout, but no rounding (mantissas truncate),
;;; no NaN, infinity or denormals (a biased exponent of 0 is zero) and
;;; no flags. A zero result is +0, overflow clamps to the largest float
;;; of the sign (7F7FFFFFH), so no result has exponent FFH and no
;;; operand should, and underflow gives +0. FMUL drops the low by low
;;; partial product.
;;;
;;; FADD and FSUB here, FMUL in ffp_fmul.inc, and FDIV, FCMP and the
;;; conversions in ffp_misc.inc, all in Z80 code; FMUL's mantissa
;;; product, fmul_mant, is each CPU's own ffp_mul.inc.
;;;
;;; A and the result are in DE:HL, D the sign and high exponent bits, so
;;; that D, E, H and L are the float's bytes from high to low; B is the
;;; float IX points to, low byte first as in memory. Each entry may
;;; change AF, BC, DE and HL, keeps IX and IY, and uses no memory but
;;; its frame on the stack; FCMP changes only the flags.

;;; FADD's returns of an operand, before it to be in reach
;;; B is zero: A, or +0 for a zero A
fadd_return_a:
        ld      A, E
        add     A, A
        ld      A, D
        adc     A, A
        ret     NZ
        jp      ffp_zero
;;; A is zero or lost: B, as FSUB flips its sign
fadd_return_b:
        ld      A, D
        xor     C
        ld      D, A
        ld      E, (IX+2)
        ld      H, (IX+1)
        ld      L, (IX+0)
        ret

        align   2
;;; A=A-B
ffp_fsub:
        ld      C, 80H          ; B's sign flipped
        jr      fadd

;;; A=A+B
;;; The larger magnitude's mantissa goes on the stack, the smaller's
;;; into D:E:H:L, aligned to it with a guard byte in L.
ffp_fadd:
        ld      C, 0
fadd:
        ld      A, D
        xor     (IX+3)
        xor     C
        ld      C, A            ; C bit 7: the signs differ, subtract
        ld      A, (IX+2)
        add     A, A
        ld      A, (IX+3)
        adc     A, A            ; B's exponent
        jr      Z, fadd_return_a
        ld      B, A
        ld      A, E
        add     A, A
        ld      A, D
        adc     A, A            ; A's exponent
        jr      Z, fadd_return_b
        cp      B
        jr      C, fadd_b_larger
        jr      NZ, fadd_a_larger
        ld      A, E            ; the same exponent: the mantissas
        cp      (IX+2)
        jr      NZ, fadd_order
        ld      A, H
        cp      (IX+1)
        jr      NZ, fadd_order
        ld      A, L
        cp      (IX+0)
fadd_order:
        ld      A, B
        jr      C, fadd_b_larger
fadd_a_larger:                  ; A=A's exponent, B=B's
        sub     B
        cp      25
        ret     NC              ; B is lost: A
        ld      B, A            ; B=exponent difference
        push    DE              ; A's sign and exponent
        ld      A, E
        or      80H
        push    AF              ; its high byte
        push    HL              ; its middle and low bytes
        ld      A, (IX+2)
        or      80H
        ld      D, A
        ld      E, (IX+1)
        ld      H, (IX+0)
        ld      L, 0            ; B's mantissa
        jr      fadd_align
fadd_b_larger:                  ; A=A's exponent, B=B's
        sub     B
        neg
        cp      25
        jr      NC, fadd_return_b ; A is lost: B
        ld      B, A            ; B=exponent difference
        push    HL
        ld      A, D
        xor     C
        ld      H, A            ; B's sign, as FSUB flips it
        ld      L, (IX+2)
        ex      (SP), HL        ; B's sign and exponent
        ld      A, (IX+2)
        or      80H
        push    AF              ; its high byte
        push    HL
        ld      H, (IX+1)
        ld      L, (IX+0)
        ex      (SP), HL        ; its middle and low bytes
        ld      A, E
        or      80H
        ld      D, A
        ld      E, H
        ld      H, L
        ld      L, 0            ; A's mantissa
fadd_align:                     ; B=places to shift right
        ld      A, B
        cp      8
        jr      C, fadd_align_bits
        ld      L, H            ; 8 places
        ld      H, E
        ld      E, D
        ld      D, 0
        sub     8
        cp      8
        jr      C, fadd_align_bits
        ld      L, H            ; 16
        ld      H, E
        ld      E, 0
        sub     8
        cp      8
        jr      C, fadd_align_bits
        ld      L, H            ; 24
        ld      H, 0
        sub     8
fadd_align_bits:
        rra
        jr      NC, fadd_align2
        srl     D
        rr      E
        rr      H
        rr      L
fadd_align2:
        rra
        jr      NC, fadd_align4
        srl     D
        rr      E
        rr      H
        rr      L
        srl     D
        rr      E
        rr      H
        rr      L
fadd_align4:
        rra
        jr      NC, fadd_aligned
        srl     D
        rr      E
        rr      H
        rr      L
        srl     D
        rr      E
        rr      H
        rr      L
        srl     D
        rr      E
        rr      H
        rr      L
        srl     D
        rr      E
        rr      H
        rr      L
fadd_aligned:
        bit     7, C
        pop     BC              ; the larger's middle and low bytes
        jr      NZ, fadd_sub
        ld      A, H            ; the guard byte adds to 0
        add     A, C
        ld      H, A
        ld      A, E
        adc     A, B
        ld      E, A
        pop     BC              ; its high byte
        ld      A, D
        adc     A, B
        ld      D, A
        pop     BC              ; its sign and exponent
        jr      NC, fadd_pack
        rr      D               ; carry out: one place right
        rr      E
        rr      H
        ld      A, C
        add     A, A
        ld      A, B
        adc     A, A
        inc     A
        cp      0FFH
        jp      NZ, ffp_pack
        jp      ffp_clamp

fadd_sub:
        xor     A               ; the guard byte from 0
        sub     L
        ld      L, A
        ld      A, C
        sbc     A, H
        ld      H, A
        ld      A, B
        sbc     A, E
        ld      E, A
        pop     BC              ; the larger's high byte
        ld      A, B
        sbc     A, D
        ld      D, A
        pop     BC              ; its sign and exponent
        jp      M, fadd_pack    ; normalized
        ld      A, C
        add     A, A
        ld      A, B
        adc     A, A
        ld      C, A            ; C=exponent
        ld      A, D
        or      A
        jr      NZ, fadd_norm_bits
fadd_norm_byte:
        or      E
        or      H
        or      L
        jp      Z, ffp_zero     ; A=B
        ld      D, E
        ld      E, H
        ld      H, L
        ld      L, 0
        ld      A, C
        sub     8
        jp      C, ffp_zero     ; underflow
        jp      Z, ffp_zero
        ld      C, A
        ld      A, D
        or      A
        jr      Z, fadd_norm_byte
        jp      M, fadd_norm_done
fadd_norm_bits:
        dec     C
        jp      Z, ffp_zero     ; underflow
        add     HL, HL
        rl      E
        rl      D
        jp      P, fadd_norm_bits
fadd_norm_done:
        ld      A, C
        jp      ffp_pack

;;; Pack the mantissa in D:E:H under the larger's high word in BC, its
;;; sign and exponent
fadd_pack:
        ld      L, H
        ld      H, E
        ld      A, C
        xor     D
        and     80H
        xor     D               ; the exponent's low bit over the mantissa's
        ld      E, A
        ld      D, B
        ret
