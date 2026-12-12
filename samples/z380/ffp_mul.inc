;;; -*- mode: asm; mode: flyspell-prog; -*-

;;; FMUL's mantissa product for the Z380 from its 16 by 16 bit MULTUW
;;; into the whole 32-bit HL: with A's mantissa A1:A0, A1 its high 16
;;; bits and A0 its low 8, and B's B1:B0 alike, the product
;;; A1*B1+A1*B0/2^8+A0*B1/2^8 from three MULTUWs, or two for a square.
;;; SWAP reaches a register's high word.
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
        push    DE              ; A1
        ld      C, (IX+1)
        ld      A, (IX+2)
        or      80H
        ld      B, A            ; BC=B1
        ld      H, 0
        multuw  HL, BC          ; HL=A0*B1
        ld      A, H
        swap    HL
        ld      H, L
        ld      L, A            ; A0*B1/2^8
        ex      DE, HL          ; HL=A1
        swap    DE              ; A0*B1/2^8 to DE's high word
        ld      E, (IX+0)
        ld      D, 0
        multuw  HL, DE          ; HL=A1*B0
        ld      A, H
        swap    HL
        ld      H, L
        ld      L, A            ; A1*B0/2^8
        swap    DE
        add     HL, DE
        ld      A, 0
        adc     A, A            ; A=bit 16 of the sum
        ex      DE, HL
        pop     HL              ; A1
        multuw  HL, BC          ; HL=A1*B1
fmul_mant_add:                  ; HL+DE, A the carries into its high word
        add     HL, DE
        adc     A, 0
        swap    HL
        ld      C, A
        ld      B, 0
        add     HL, BC
        ld      B, H
        ld      C, L
        swap    HL
        ret
fmul_square:                    ; A1*A1+2*(A1*A0/2^8)
        ld      B, D
        ld      C, E            ; BC=A1
        ld      H, 0
        multuw  HL, BC          ; HL=A0*A1
        ld      A, H
        swap    HL
        ld      H, L
        ld      L, A            ; A1*A0/2^8
        add     HL, HL
        ld      A, 0
        adc     A, A            ; A=bit 16 of twice that
        ex      DE, HL
        ld      H, B
        ld      L, C
        multuw  HL, HL          ; HL=A1*A1
        jr      fmul_mant_add
