;;; -*- mode: asm; mode: flyspell-prog; -*-

;;; FMUL of our own fast floating point in Z80 code for all the builds,
;;; around each CPU's fmul_mant; see ffp.inc.

        align   2
;;; A=A*B
;;; fmul_mant multiplies A's mantissa, D:E:L, by B's into B:C:H:L.
ffp_fmul:
        ld      C, (IX+2)
        ld      A, (IX+3)
        ld      B, A
        sla     C
        adc     A, A            ; B's exponent
        jp      Z, ffp_zero
        ld      C, A
        ld      A, B
        xor     D
        and     80H
        ld      B, A            ; B bit 7=the product's sign
        ld      A, E
        add     A, A
        ld      A, D
        adc     A, A            ; A's exponent
        jp      Z, ffp_zero
        add     A, C
        ld      C, A
        jr      NC, fmul_sum
        inc     B               ; BC=sum of the exponents, the sign in bit 7
fmul_sum:
        push    BC
        ld      A, E
        or      80H
        ld      D, A
        ld      E, H
        call    fmul_mant
        pop     DE              ; D=sign and sum bit 8, E=sum's low byte
        bit     7, B
        jr      NZ, fmul_normal
        add     HL, HL          ; one place left
        rl      C
        rl      B
        dec     DE
fmul_normal:
        ld      A, E
        bit     0, D
        jr      NZ, fmul_high
        sub     126
        jp      C, ffp_zero     ; underflow
        jp      Z, ffp_zero
        jr      fmul_pack
fmul_high:
        sub     126
        jr      NC, fmul_clamp
        cp      0FFH
        jr      Z, fmul_clamp
fmul_pack:                      ; B:C:H=mantissa, A=exponent, D bit 7=sign
        ld      L, H
        ld      H, C
        sla     B               ; drop the hidden bit
        srl     A               ; F.C=exponent's low bit
        rr      B
        ld      E, B
        ld      C, A
        ld      A, D
        and     80H
        or      C
        ld      D, A
        ret
fmul_clamp:
        ld      B, D
        jp      ffp_clamp
