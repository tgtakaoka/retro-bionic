;;; -*- mode: asm; mode: flyspell-prog; -*-

;;; FMUL's mantissa product for the Z80, which has no multiply: with
;;; A's mantissa A1:A0, A1 its high 16 bits and A0 its low 8, and B's
;;; B1:B0 alike, the product A1*B1+A1*B0/2^8+A0*B1/2^8 from four 16 by
;;; 8 bit shift-and-add multiplies, or three for a square.
;;; @param DE A1
;;; @param L A0
;;; @param IX B
;;; @return B:C:H:L product
;;; @clobber AF DE
        align   2
fmul_mant:
        push    HL              ; A0
        ld      A, L
        cp      (IX+0)
        jr      NZ, fmul_mant4
        ld      A, E
        cp      (IX+1)
        jr      NZ, fmul_mant4
        ld      A, (IX+2)
        or      80H
        cp      D
        jr      Z, fmul_square
fmul_mant4:
        ld      A, (IX+0)
        call    mul16x8         ; A1*B0
        ld      B, A
        ld      C, H
        ld      A, (IX+1)
        call    mul16x8         ; A1*B1's low byte
        add     HL, BC
        adc     A, 0
        ld      B, A
        ld      C, H
        ex      (SP), HL        ; L=A0, the product's low byte stacked
        push    HL
        ld      A, (IX+2)
        or      80H
        call    mul16x8         ; A1*B1's high byte
        add     HL, BC
        adc     A, 0
        ld      B, A
        ld      C, H
        ld      H, L
        pop     DE
        ld      A, E            ; A0
        pop     DE
        ld      L, E            ; B:C:H:L=A1*B1+A1*B0/2^8
        push    HL
        ld      L, A
        ld      A, (IX+2)
        or      80H
        ld      D, A
        ld      E, (IX+1)       ; DE=B1
        ld      A, L
        call    mul16x8         ; A0*B1
        ld      L, H
        ld      H, A
        pop     DE
        add     HL, DE
        ret     NC
        inc     BC
        ret
fmul_square:                    ; A1*A1+2*(A1*A0/2^8)
        ld      A, E
        call    mul16x8         ; A1*its low byte
        ld      B, A
        ld      C, H
        ex      (SP), HL        ; L=A0, the product's low byte stacked
        push    HL
        ld      A, D
        call    mul16x8         ; A1*its high byte
        add     HL, BC
        adc     A, 0
        ld      B, A
        ld      C, H
        ld      H, L
        ex      (SP), HL        ; L=A0, the product's next byte stacked
        ld      A, L
        call    mul16x8         ; A1*A0
        ld      L, H
        ld      H, A
        pop     DE
        ld      A, D
        pop     DE
        ld      D, A            ; DE=the product's low 16 bits
        add     HL, HL
        jr      NC, fmul_square_add
        inc     BC
fmul_square_add:
        add     HL, DE
        ret     NC
        inc     BC
        ret

        align   2
;;; A:HL=DE*A
;;; @clobber F
mul16x8:
        ld      HL, 0
        add     A, A
        jr      NC, mul16x8_1
        ld      H, D
        ld      L, E
mul16x8_1:
        add     HL, HL
        rla
        jr      NC, mul16x8_2
        add     HL, DE
        adc     A, 0
mul16x8_2:
        add     HL, HL
        rla
        jr      NC, mul16x8_3
        add     HL, DE
        adc     A, 0
mul16x8_3:
        add     HL, HL
        rla
        jr      NC, mul16x8_4
        add     HL, DE
        adc     A, 0
mul16x8_4:
        add     HL, HL
        rla
        jr      NC, mul16x8_5
        add     HL, DE
        adc     A, 0
mul16x8_5:
        add     HL, HL
        rla
        jr      NC, mul16x8_6
        add     HL, DE
        adc     A, 0
mul16x8_6:
        add     HL, HL
        rla
        jr      NC, mul16x8_7
        add     HL, DE
        adc     A, 0
mul16x8_7:
        add     HL, HL
        rla
        ret     NC
        add     HL, DE
        adc     A, 0
        ret
