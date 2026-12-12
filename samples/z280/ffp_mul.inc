;;; -*- mode: asm; mode: flyspell-prog; -*-

;;; FMUL's mantissa product for the Z280 from its 16 by 16 bit MULTUW:
;;; with A's mantissa A1:A0, A1 its high 16 bits and A0 its low 8, and
;;; B's B1:B0 alike, the product A1*B1+A1*B0/2^8+A0*B1/2^8 from three
;;; MULTUWs, or two for a square.
;;; @param DE A1
;;; @param L A0
;;; @param IX B
;;; @return B:C:H:L product
;;; @clobber AF DE
        align   2
fmul_mant:
        ld      A, L
        cp      (IX+0)
        jr      NZ, fmul_mant3
        ld      A, E
        cp      (IX+1)
        jr      NZ, fmul_mant3
        ld      A, (IX+2)
        or      80H
        cp      D
        jr      Z, fmul_square
fmul_mant3:
        ld      C, (IX+1)
        ld      A, (IX+2)
        or      80H
        ld      B, A            ; BC=B1
        push    DE              ; A1
        ld      H, 0
        multuw  HL, BC          ; DE:HL=A0*B1
        ld      L, H
        ld      H, E
        ex      (SP), HL        ; A0*B1/2^8 stacked, HL=A1
        push    HL
        ld      E, (IX+0)
        ld      D, 0
        multuw  HL, DE          ; DE:HL=A1*B0
        ld      L, H
        ld      H, E
        ex      (SP), HL        ; A1*B0/2^8 stacked, HL=A1
        multuw  HL, BC          ; DE:HL=A1*B1
        pop     BC
        add     HL, BC
        jr      NC, fmul_mant_add
        inc     DE
fmul_mant_add:
        pop     BC
        add     HL, BC
        jr      NC, fmul_mant_end
        inc     DE
fmul_mant_end:
        ld      B, D
        ld      C, E
        ret
fmul_square:                    ; A1*A1+2*(A1*A0/2^8)
        ld      B, D
        ld      C, E            ; BC=A1
        ld      H, 0
        multuw  HL, BC          ; DE:HL=A0*A1
        ld      L, H
        ld      H, E
        add     HL, HL
        push    HL              ; twice A1*A0/2^8, but bit 16
        sbc     A, A            ; A=-bit 16
        ld      H, B
        ld      L, C
        multuw  HL, HL          ; DE:HL=A1*A1
        pop     BC
        add     HL, BC
        jr      NC, fmul_square_add
        inc     DE
fmul_square_add:
        or      A
        jr      Z, fmul_mant_end
        inc     DE
        jr      fmul_mant_end
