;;; -*- mode: asm; mode: flyspell-prog; -*-

;;; FMUL's mantissa product for the Z180 from its 8 by 8 bit MLT: with
;;; A's mantissa bytes A2:A1:A0 and B's B2:B1:B0, the product
;;; A1*B1+A1*B0/2^8+A0*B1/2^8 of ../z80/ffp_mul.inc, where A1 is A2:A1
;;; and B1 is B2:B1, is
;;;   A2*B2*2^16 + (A2*B1+A1*B2)*2^8
;;;   + A1*B1 + A2*B0 + A0*B2 + int(A1*B0/2^8) + int(A0*B1/2^8),
;;; eight MLTs, or five for a square, summed a byte column at a time.
;;; @param DE A2:A1
;;; @param L A0
;;; @param IX B
;;; @return B:C:H:L product
;;; @clobber AF DE
        align   2
fmul_mant:
        ld      A, L
        cp      (IX+0)
        jr      NZ, fmul_mant8
        ld      A, E
        cp      (IX+1)
        jr      NZ, fmul_mant8
        ld      A, (IX+2)
        or      80H
        cp      D
        jr      Z, fmul_square
fmul_mant8:
        ld      C, L
        ld      B, (IX+1)
        mlt     BC              ; A0*B1
        ld      H, B
        ld      A, (IX+2)
        or      80H
        ld      B, A
        ld      C, L
        mlt     BC              ; A0*B2
        ld      L, H
        ld      H, 0
        add     HL, BC
        ld      A, 0
        adc     A, A
        ld      B, E
        ld      C, (IX+0)
        mlt     BC              ; A1*B0
        ld      C, B
        ld      B, 0
        add     HL, BC
        adc     A, 0
        ld      B, D
        ld      C, (IX+0)
        mlt     BC              ; A2*B0
        add     HL, BC
        adc     A, 0
        ld      B, E
        ld      C, (IX+1)
        mlt     BC              ; A1*B1
        add     HL, BC
        adc     A, 0
        push    HL              ; the product's low byte
        ld      L, H
        ld      H, A
        ld      B, D
        ld      C, (IX+1)
        mlt     BC              ; A2*B1
        add     HL, BC
        ld      A, 0
        adc     A, A
        ld      C, E
        ld      E, A
        ld      A, (IX+2)
        or      80H
        ld      B, A
        mlt     BC              ; A1*B2
        add     HL, BC
        ld      A, E
        adc     A, 0
        ld      E, L            ; the product's second byte
        ld      L, H
        ld      H, A
        ld      A, (IX+2)
        or      80H
        ld      B, A
        ld      C, D
        mlt     BC              ; A2*B2
        add     HL, BC
fmul_mant_end:
        ld      B, H
        ld      C, L
        ld      H, E
        pop     DE
        ld      L, E
        ret
fmul_square:                    ; A1*A1+2*(A1*A0/2^8)
        ld      B, E
        ld      C, L
        mlt     BC              ; A1*A0
        ld      H, B
        ld      B, D
        ld      C, L
        mlt     BC              ; A2*A0
        ld      L, H
        ld      H, 0
        add     HL, BC
        add     HL, HL          ; twice A1*A0/2^8
        ld      A, 0
        adc     A, A
        ld      B, E
        ld      C, E
        mlt     BC              ; A1*A1
        add     HL, BC
        adc     A, 0
        push    HL              ; the product's low byte
        ld      L, H
        ld      H, A
        ld      B, D
        ld      C, E
        mlt     BC              ; A2*A1
        ld      A, 0
        add     HL, BC
        adc     A, A
        add     HL, BC
        adc     A, 0
        ld      E, L            ; the product's second byte
        ld      L, H
        ld      H, A
        ld      B, D
        ld      C, D
        mlt     BC              ; A2*A2
        add     HL, BC
        jr      fmul_mant_end
