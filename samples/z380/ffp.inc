;;; -*- mode: asm; mode: flyspell-prog; -*-

;;; FADD and FSUB of ../z80/ffp.inc rewritten for the Z380, bit for bit
;;; the same: the larger magnitude's 32-bit mantissa in HL, its high
;;; word behind SWAP, and the smaller's in BC:DE, which SRLW and RRW
;;; align, the low byte a guard for what it loses. IY holds the
;;; larger's sign and exponent word meanwhile. A and the result are in
;;; DE:HL and B is the float IX points to, as in ../z80/ffp.inc.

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
        ld      B, A
        ld      A, C
        and     80H
        or      B               ; A=exponent difference, bit 7 subtract
        push    IY
        ld      IY, DE          ; A's sign and exponent
        set     7, E
        ld      D, L
        ld      L, H
        ld      H, E
        swap    HL
        ld      H, D
        ld      L, 0            ; A's mantissa in HL
        ld      BC, (IX+1)
        set     7, B
        ld      D, (IX+0)
        ld      E, 0            ; B's in BC:DE
        jr      fadd_align
fadd_b_larger:                  ; A=A's exponent, B=B's
        sub     B
        neg
        cp      25
        jr      NC, fadd_return_b ; A is lost: B
        push    IY
        ld      B, A
        ld      A, D
        xor     C
        ld      IYU, A          ; B's sign, as FSUB flips it
        ld      A, (IX+2)
        ld      IYL, A          ; and exponent
        ld      A, C
        and     80H
        or      B               ; A=exponent difference, bit 7 subtract
        set     7, E
        ld      B, E
        ld      C, H
        ld      D, L
        ld      E, 0            ; A's mantissa in BC:DE
        ld      HL, (IX+1)
        set     7, H
        swap    HL
        ld      H, (IX+0)
        ld      L, 0            ; B's in HL
fadd_align:                     ; A bits 0-4: places to shift right
        bit     4, A
        jr      Z, fadd_align8
        ld      DE, BC          ; 16 places
        ld      BC, 0
fadd_align8:
        bit     3, A
        jr      Z, fadd_align_bits
        ld      E, D            ; 8
        ld      D, C
        ld      C, B
        ld      B, 0
fadd_align_bits:
        bit     2, A
        jr      Z, fadd_align2
        srlw    BC
        rrw     DE
        srlw    BC
        rrw     DE
        srlw    BC
        rrw     DE
        srlw    BC
        rrw     DE
fadd_align2:
        bit     1, A
        jr      Z, fadd_align1
        srlw    BC
        rrw     DE
        srlw    BC
        rrw     DE
fadd_align1:
        bit     0, A
        jr      Z, fadd_aligned
        srlw    BC
        rrw     DE
fadd_aligned:
        bit     7, A
        jr      NZ, fadd_sub
        add     HL, DE
        swap    HL
        adc     HL, BC          ; HL=sum's high word, its low word behind
        jr      C, fadd_carry
;;; Pack the mantissa in HL and its low word behind under the larger's
;;; high word in IY, its sign and exponent
fadd_pack:
        ld      D, IYU
        ld      A, IYL
        xor     H
        and     80H
        xor     H               ; the exponent's low bit over the mantissa's
        ld      E, A
        ld      A, L
        swap    HL
        ld      L, H
        ld      H, A
        pop     IY
        ret
fadd_carry:                     ; carry out: one place right
        rrw     HL
        swap    HL
        rrw     HL
        ld      A, IYL
        add     A, A
        ld      A, IYU
        ld      B, A            ; sign
        adc     A, A
        inc     A               ; exponent
        pop     IY
        cp      0FFH
        jp      Z, ffp_clamp
        ld      C, H
        swap    HL
        ld      D, H
        ld      E, L
        ld      H, C
        jp      ffp_pack

fadd_sub:
        or      A
        sbc     HL, DE
        swap    HL
        sbc     HL, BC          ; HL=difference's high word, its low behind
        jp      M, fadd_pack    ; normalized
        swap    HL
        ld      DE, HL
        swap    HL              ; HL:DE=difference
        ld      A, IYL
        add     A, A
        ld      A, IYU
        pop     IY
        ld      B, A            ; sign
        adc     A, A
        ld      C, A            ; exponent
        ld      A, H
        or      L
        jr      NZ, fadd_norm8
        ld      A, D
        or      E
        jp      Z, ffp_zero     ; A=B
        ld      HL, DE          ; 16 places left
        ld      DE, 0
        ld      A, C
        sub     16
        jp      C, ffp_zero     ; underflow
        jp      Z, ffp_zero
        ld      C, A
fadd_norm8:
        ld      A, H
        or      A
        jr      NZ, fadd_norm1
        ld      H, L            ; 8
        ld      L, D
        ld      D, E
        ld      E, 0
        ld      A, C
        sub     8
        jp      C, ffp_zero     ; underflow
        jp      Z, ffp_zero
        ld      C, A
fadd_norm1:
        bit     7, H
        jr      NZ, fadd_norm_done
fadd_norm_bits:
        dec     C
        jp      Z, ffp_zero     ; underflow
        slaw    DE
        rlw     HL
        jp      P, fadd_norm_bits
fadd_norm_done:
        ld      A, D
        ld      D, H
        ld      E, L
        ld      H, A
        ld      A, C
        jp      ffp_pack
