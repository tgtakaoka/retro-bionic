;;; -*- mode: asm; mode: flyspell-prog; -*-

;;; Our own fast floating point, in the spirit of MC68343 FFP: single
;;; precision in the IEEE layout, but no rounding (mantissas truncate),
;;; no NaN, infinity or denormals (a biased exponent of 0 is zero) and
;;; no flags. A zero result is +0, overflow clamps to the largest float
;;; of the sign (7F7FFFFF), so no result has exponent FF and no operand
;;; should, and underflow gives +0. FMUL drops the low by low partial
;;; product.
;;;
;;; A and the result are FPA, a float in on-chip RAM, and B is the float
;;; P3 points to, which may be FPA itself. Floats are little endian, as
;;; the INS8070 stores words. Each entry may change EA, T, P2 and the
;;; working storage, which makes it not reentrant; P3 is kept. FPA and
;;; FFPW are in ffp_entry.inc.
;;;
;;; MPY EA,T doubles as a barrel shifter: T=2^n shifts EA left by n
;;; places, and only T and the low n bits of A are used, which do not
;;; depend on EA's sign. A product's operands are kept positive, below
;;; 2^15, so its high word is right too.

;;; Working storage
FB      =       FFPW            ; B, the smaller operand, 4 bytes
R       =       FFPW+4          ; result mantissa, 4 bytes
MB      =       FFPW+8          ; the smaller mantissa aligned, 4 bytes
TMP     =       FFPW+12         ; 2 bytes
TMP2    =       FFPW+14         ; 2 bytes
CO      =       FFPW+16         ; carry out, bit 7
EL      =       FFPW+17         ; result exponent
SG      =       FFPW+18         ; result sign, bit 7
DD      =       FFPW+19         ; exponent difference, places normalized
EXP     =       FFPW+20         ; result exponent*2^6, 2 bytes
U       =       FFPW+22         ; 3 bytes
SGB     =       FFPW+22         ; FADD: B's sign flip, bit 7
DS      =       FFPW+23         ; FADD: the signs differ, bit 7
BL      =       FFPW+24         ; FADD: 0 when L is B

;;; Shift factors by index i=1..7: 2^(8-i), 2^(7-i), 2^(8-i)-1
TB:
        .dbyte  0
        .byte   0, 0
        .dbyte  128
        .byte   64, 127
        .dbyte  64
        .byte   32, 63
        .dbyte  32
        .byte   16, 31
        .dbyte  16
        .byte   8, 15
        .dbyte  8
        .byte   4, 7
        .dbyte  4
        .byte   2, 3
        .dbyte  2
        .byte   1, 1

;;; FPA=FPA-B
ffp_fsub:
        ld      A, =X'80        ; B's sign flipped
        bra     fadd_sgb
;;; FPA=FPA+B
;;; Mantissas add as 32 bits, the low byte a guard for what the smaller
;;; operand loses to its alignment. The larger exponent is L, ending up
;;; in FPA, and P2 points to the smaller S; equal exponents may leave a
;;; negative difference, negated after.
ffp_fadd:
        ld      A, =0
fadd_sgb:
        st      A, SGB
        xor     A, 3, P3
        xor     A, FPA+3
        st      A, DS           ; bit 7: the signs differ
        ld      EA, 2, P3
        sl      EA
        ld      A, E            ; B's exponent
        bz      fadd_b_zero
        st      A, DD
        ld      EA, FPA+2
        sl      EA
        ld      A, E            ; A's exponent
        bz      fadd_copy_b     ; A=0: B
        st      A, EL
        sub     A, DD
        st      A, TMP          ; A's exponent-B's
        ld      A, S
        bp      fadd_b_larger   ; borrow
        ld      A, TMP
        st      A, DD           ; d
        bp      fadd_a_near
fadd_rts:
        ret                     ; B is lost
fadd_b_zero:                    ; A, or +0 for a zero A
        ld      EA, FPA+2
        sl      EA
        ld      A, E
        bnz     fadd_rts
fadd_zero:
        ld      EA, =0
        st      EA, FPA
        st      EA, FPA+2
        ret
fadd_copy_b:                    ; FPA=B, its sign flipped by SGB
        ld      EA, 0, P3
        st      EA, FPA
        ld      EA, 2, P3
        xch     A, E
        xor     A, SGB
        xch     A, E
        st      EA, FPA+2
        ret
fadd_a_near:
        sub     A, =25
        bp      fadd_rts        ; d>=25
        st      A, BL           ; bit 7 set: L is A
        ld      EA, P3
        ld      P2, EA          ; S is B
        bra     fadd_align
fadd_b_larger:
        ld      A, DD
        st      A, EL           ; B's exponent
        ld      A, TMP
        xor     A, =X'FF
        add     A, =1
        st      A, DD           ; d
        bp      fadd_b_near
        bra     fadd_copy_b     ; A is lost
fadd_b_near:
        sub     A, =25
        bp      fadd_copy_b
        ld      A, =0
        st      A, BL           ; L is B
        ld      P2, =FPA        ; S is A
fadd_align:                     ; MB=S's mantissa*2^8>>d
        ld      A, DD
        bnz     fadd_k1
        st      A, MB           ; d=0
        ld      EA, 0, P2
        st      EA, MB+1
        ld      A, 2, P2
        or      A, =X'80
        st      A, MB+3
        jmp     fadd_aligned
fadd_k1:
        sub     A, =1
        bnz     fadd_k2
        ld      EA, 1, P2
        xch     A, E
        or      A, =X'80
        xch     A, E
        sr      EA
        st      EA, MB+2
        ld      EA, 0, P2
        sl      EA
        sl      EA
        sl      EA
        sl      EA
        sl      EA
        sl      EA
        sl      EA
        st      EA, MB
        jmp     fadd_aligned
fadd_k2:
        sub     A, =1
        bnz     fadd_k3
        ld      EA, 1, P2
        xch     A, E
        or      A, =X'80
        xch     A, E
        sr      EA
        sr      EA
        st      EA, MB+2
        ld      EA, 0, P2
        sl      EA
        sl      EA
        sl      EA
        sl      EA
        sl      EA
        sl      EA
        st      EA, MB
        jmp     fadd_aligned
fadd_k3:
        sub     A, =1
        bnz     fadd_k4
        ld      EA, 1, P2
        xch     A, E
        or      A, =X'80
        xch     A, E
        sr      EA
        sr      EA
        sr      EA
        st      EA, MB+2
        ld      EA, 0, P2
        sl      EA
        sl      EA
        sl      EA
        sl      EA
        sl      EA
        st      EA, MB
        jmp     fadd_aligned
fadd_k4:
        sub     A, =1
        bnz     fadd_k5
        ld      EA, 1, P2
        xch     A, E
        or      A, =X'80
        xch     A, E
        sr      EA
        sr      EA
        sr      EA
        sr      EA
        st      EA, MB+2
        ld      EA, 0, P2
        sl      EA
        sl      EA
        sl      EA
        sl      EA
        st      EA, MB
        jmp     fadd_aligned
fadd_k5:
        sub     A, =1
        bnz     fadd_k6
        ld      EA, 1, P2
        xch     A, E
        or      A, =X'80
        xch     A, E
        sr      EA
        sr      EA
        sr      EA
        sr      EA
        sr      EA
        st      EA, MB+2
        ld      EA, 0, P2
        sl      EA
        sl      EA
        sl      EA
        st      EA, MB
        jmp     fadd_aligned
fadd_k6:
        sub     A, =1
        bnz     fadd_k7
        ld      EA, 1, P2
        xch     A, E
        or      A, =X'80
        xch     A, E
        sr      EA
        sr      EA
        sr      EA
        sr      EA
        sr      EA
        sr      EA
        st      EA, MB+2
        ld      EA, 0, P2
        sl      EA
        sl      EA
        st      EA, MB
        jmp     fadd_aligned
fadd_k7:
        sub     A, =1
        bnz     fadd_far
        ld      EA, 1, P2
        xch     A, E
        or      A, =X'80
        xch     A, E
        sr      EA
        sr      EA
        sr      EA
        sr      EA
        sr      EA
        sr      EA
        sr      EA
        st      EA, MB+2
        ld      EA, 0, P2
        sl      EA
        st      EA, MB
        jmp     fadd_aligned
fadd_far:                       ; d=8..24: by MPY and whole bytes
        ld      EA, 0, P2
        st      EA, FB
        ld      EA, 2, P2
        st      EA, FB+2
        ld      A, DD
        and     A, =7           ; k=d%8
        bz      fadd_k0
        sl      A
        sl      A
        add     A, =TB & X'FF
        xch     A, E
        ld      A, =TB >> 8
        xch     A, E
        ld      P2, EA          ; P2=TB+4k
        ld      EA, FB+1
        xch     A, E
        and     A, =X'7F
        xch     A, E
        ld      T, 0, P2
        mpy     EA, T           ; (m2:m1)<<(8-k), the hidden bit off
        add     A, 2, P2        ; and on
        st      A, MB+3
        ld      EA, T
        st      EA, MB+1
        ld      EA, FB
        ld      T, 0, P2
        mpy     EA, T           ; (m1:m0)<<(8-k)
        ld      EA, T
        st      EA, MB          ; MB=the mantissa<<(8-k)
        bra     fadd_bytes
fadd_k0:
        st      A, MB           ; A=0
        ld      EA, FB
        st      EA, MB+1
        ld      A, FB+2
        or      A, =X'80
        st      A, MB+3         ; MB=the mantissa<<8
fadd_bytes:
        ld      A, DD
        and     A, =X'18        ; 8*(d/8)
        sub     A, =8
        bz      fadd_q1
        sub     A, =8
        bz      fadd_q2
        ld      A, MB+3         ; 3 bytes right
        st      A, MB
        ld      EA, =0
        st      EA, MB+1
        st      A, MB+3
        bra     fadd_aligned
fadd_q2:
        ld      EA, MB+2        ; 2 bytes right
        st      EA, MB
        ld      EA, =0
        st      EA, MB+2
        bra     fadd_aligned
fadd_q1:
        ld      EA, MB+1        ; 1 byte right
        st      EA, MB
        ld      A, MB+3
        st      A, MB+2
        ld      A, =0
        st      A, MB+3
fadd_aligned:
        ld      A, BL
        bnz     fadd_l
        ld      EA, 0, P3       ; L is B: to FPA
        st      EA, FPA
        ld      EA, 2, P3
        xch     A, E
        xor     A, SGB
        xch     A, E
        st      EA, FPA+2
fadd_l:
        ld      A, DS
        bp      fadd_add
        jmp     fadd_sub

;;; The same signs: the guard byte cannot carry, so the top 24 bits add,
;;; the low 16 into FPA, the top 8 into R+3
fadd_add:
        ld      A, FPA+2
        or      A, =X'80
        add     A, MB+3
        st      A, R+3
        ld      A, S
        st      A, CO           ; carry out of the top byte
        ld      EA, FPA
        add     EA, MB+1
        st      EA, FPA
        ld      A, S
        bp      fadd_add_c
        ild     A, R+3
        bnz     fadd_add_c
        ld      A, =X'80
        st      A, CO
fadd_add_c:
        ld      A, CO
        bp      fadd_add_pack
        or      S, =X'80        ; carried out: one place right, 1 in from the link
        ld      A, R+3
        rrl     A
        st      A, R+3
        ld      A, FPA+1
        rrl     A
        st      A, FPA+1
        ld      A, FPA
        rrl     A
        st      A, FPA
        ld      EA, FPA+2
        add     EA, =X'80       ; exponent+1
        st      EA, FPA+2
        sl      EA
        ld      A, E
        xor     A, =X'FF
        bz      fadd_clamp      ; exponent FF
fadd_add_pack:
        ld      A, FPA+2
        and     A, =X'80
        xor     A, =X'80
        xor     A, R+3          ; exponent bit 0 for the hidden bit
        st      A, FPA+2
        ret
fadd_clamp:
        ld      EA, =X'FFFF
        st      EA, FPA
        ld      A, =X'7F
        st      A, FPA+2        ; FPA+3 is already s|7F
        ret

;;; Opposite signs: R=L-the aligned smaller, 32 bits
fadd_sub:
        ld      A, FPA
        ld      E, A
        ld      A, =0           ; EA=m0:00
        sub     EA, MB
        st      EA, R
        ld      A, S
        st      A, CO           ; CY=1: no borrow
        ld      EA, FPA+1
        xch     A, E
        or      A, =X'80
        xch     A, E
        sub     EA, MB+2
        st      EA, R+2
        ld      A, CO
        bp      fadd_sub_borrow
fadd_sub_sign:
        ld      A, FPA+3
        and     A, =X'80
        st      A, SG
        ld      A, DD
        bnz     fadd_norm_d     ; d>0: positive
        ld      A, R+3
        bp      fadd_norm       ; equal exponents and positive
        ld      EA, =0          ; negative: negate it, and the sign
        sub     EA, R
        st      EA, R
        ld      A, S
        st      A, CO
        ld      EA, =0
        sub     EA, R+2
        st      EA, R+2
        ld      A, SG
        xor     A, =X'80
        st      A, SG
        ld      A, CO
        bp      fadd_neg_borrow
        bra     fadd_norm
fadd_sub_borrow:
        ld      EA, R+2
        sub     EA, =1
        st      EA, R+2
        bra     fadd_sub_sign
fadd_neg_borrow:
        ld      EA, R+2
        sub     EA, =1
        st      EA, R+2
        bra     fadd_norm
fadd_norm_d:
        ld      A, =0
        st      A, DD           ; places normalized
fadd_norm:
        ld      A, R+3
        bnz     fadd_norm_bits
        ld      EA, R+1
        or      A, E
        or      A, R
        bnz     fadd_norm_bytes
        jmp     fadd_zero       ; L=B
fadd_norm_bytes:
        ld      EA, R+1         ; a byte left
        st      EA, R+2
        ld      A, R
        st      A, R+1
        ld      A, =0
        st      A, R
        ld      A, DD
        add     A, =8
        st      A, DD
        ld      A, R+3
        bz      fadd_norm_bytes
fadd_norm_bits:
        bp      fadd_nz1
        jmp     fadd_norm_exp   ; normalized
fadd_nz1:
        sl      A
        bp      fadd_nz2
        ild     A, DD           ; one place left
        ld      EA, R+2
        sl      EA
        st      EA, MB+2
        ld      EA, R+1
        sl      EA
        st      EA, MB+1
        ld      EA, R
        sl      EA
        xch     A, E
        st      A, R+1
        ld      EA, MB+2
        st      EA, R+2
        bra     fadd_norm_exp
fadd_nz2:
        sl      A
        bp      fadd_nz3
        ld      A, =2
        bra     fadd_shift
fadd_nz3:
        sl      A
        bp      fadd_nz4
        ld      A, =3
        bra     fadd_shift
fadd_nz4:
        sl      A
        bp      fadd_nz5
        ld      A, =4
        bra     fadd_shift
fadd_nz5:
        sl      A
        bp      fadd_nz6
        ld      A, =5
        bra     fadd_shift
fadd_nz6:
        sl      A
        bp      fadd_nz7
        ld      A, =6
        bra     fadd_shift
fadd_nz7:
        ld      A, =7
fadd_shift:                     ; A=n places left, 1..7
        push    A
        add     A, DD
        st      A, DD
        pop     A
        sl      A
        sl      A
        xor     A, =X'FF
        add     A, =33+(TB & X'FF)
        xch     A, E
        ld      A, =TB >> 8
        xch     A, E
        ld      P2, EA          ; P2=TB+4*(8-n)
        ld      T, 0, P2
        ld      EA, R+2
        mpy     EA, T           ; (R3:R2)<<n
        ld      EA, T
        st      EA, R+2
        ld      T, 0, P2
        ld      EA, R
        mpy     EA, T           ; (R1:R0)<<n
        and     A, 3, P2        ; R1's top n bits
        or      A, R+2
        st      A, R+2
        ld      EA, T
        xch     A, E
        st      A, R+1
fadd_norm_exp:                  ; exponent-DD, +0 at 0 or below
        ld      A, EL
        bp      fadd_norm_low
        sub     A, DD           ; 128-31 or above
        st      A, EL
        bra     fpack
fadd_norm_low:
        sub     A, DD
        st      A, EL
        bz      fadd_zero_j
        bp      fpack
fadd_zero_j:
        jmp     fadd_zero

;;; Pack EL, SG and the mantissa R+1..R+3, its top bit set, into FPA
fpack:
        ld      A, EL
        ld      E, A
        ld      A, =0
        sr      EA              ; E=exponent>>1, A=exponent bit 0
        xor     A, =X'80
        xor     A, R+3          ; for the hidden bit
        xch     A, E
        or      A, SG
        xch     A, E
        st      EA, FPA+2
        ld      EA, R+1
        st      EA, FPA
        ret

;;; FPA=FPA*B
;;; With A's mantissa a1:a0, a1 its 16 high bits and a0 the low 8, and
;;; B's b1:b0, the product is a1*b1+(a1*b0)/2^8+(a0*b1)/2^8, each of the
;;; two last truncated. MPY needs T below 2^15, so a1=2^15+a1' and
;;; a1*b1=2^30+2^15*(a1'+b1')+a1'*b1'; four MPYs, or two for a square.
ffp_fmul:
        ld      EA, 0, P3
        sub     EA, FPA
        or      A, E
        bnz     fmul_general_j
        ld      EA, 2, P3
        sub     EA, FPA+2
        or      A, E
        bz      fmul_square
fmul_general_j:
        jmp     fmul_general
fmul_zero:
        ld      EA, =0
        st      EA, FPA
        st      EA, FPA+2
        ret
fmul_sq_clamp:
        ld      EA, =X'FFFF
        st      EA, FPA
        ld      EA, =X'7F7F
        st      EA, FPA+2
        ret

;;; A*A=a1*a1+2*((a1*a0)/2^8): a1'^2+2^16*(a1'+2^14)+2^8*a0+2*(a1'*a0/2^8),
;;; the last the high bits of the product a1'*(2*a0) but bit 0. Its
;;; exponent is 2*e-126 for a product from 2^31 or 2*e-127 below; e from
;;; 64 to 190 keeps both from 1 to 254.
fmul_square:
        ld      EA, FPA+2
        sl      EA
        ld      A, E            ; e
        bz      fmul_zero
        bp      fmul_sq_low
        sub     A, =191
        bp      fmul_sq_clamp   ; overflow
        add     A, =191-64
        bra     fmul_sq_exp
fmul_sq_low:
        sub     A, =64
        bp      fmul_sq_exp
        jmp     fmul_zero       ; underflow
fmul_sq_exp:
        st      A, EL           ; e-64, the high byte of a product below 2^31
        ld      EA, FPA+1
        xch     A, E
        and     A, =X'7F
        xch     A, E            ; a1'
        ld      T, EA
        st      EA, TMP
        mpy     EA, T           ; a1'^2
        add     EA, TMP
        add     EA, =X'4000
        st      EA, R+2
        ld      EA, T
        st      EA, R
        ld      EA, =0
        ld      A, FPA
        sl      EA              ; 2*a0
        ld      T, TMP
        mpy     EA, T           ; a1'*2*a0, A:T(high) its middle 16 bits
        add     A, FPA          ; +2^8*a0
        st      A, MB+1
        ld      A, S
        bp      fmul_sq_mid
        ild     A, R+2
        bnz     fmul_sq_mid
        ild     A, R+3
fmul_sq_mid:
        ld      EA, T
        xch     A, E
        and     A, =X'FE
        st      A, MB
        ld      EA, R
        add     EA, MB
        st      EA, R
        ld      A, S
        bp      fmul_sq_norm
        ild     A, R+2
        bnz     fmul_sq_norm
        ild     A, R+3
fmul_sq_norm:
        ld      A, R+3
        bp      fmul_sq_shift
        xor     A, =X'80        ; 2^31 and above: exponent bit 0 clear
        st      A, FPA+2
        ld      EA, R+1
        st      EA, FPA
        ild     A, EL
        st      A, FPA+3
        ret
fmul_sq_shift:                  ; one place left: exponent bit 0 set
        ld      EA, R+2
        sl      EA
        st      EA, MB+2
        ld      EA, R+1
        sl      EA
        st      EA, MB+1
        ld      EA, R
        sl      EA
        st      EA, MB
        ld      EA, MB+1
        st      EA, FPA
        ld      A, MB+3
        st      A, FPA+2
        ld      A, EL
        st      A, FPA+3
        ret

;;; A*B: a1'*b1'+2^30+2^7*(fa+fb)+(a1'*b0)/2^8+(a0*b1')/2^8, fa and fb
;;; the 23-bit fractions; 2^7*(fa+fb) sums 2^15*(a1'+b1') and 2^7*(a0+b0)
;;; from the cross products.
fmul_g_zero:
        jmp     fmul_zero
fmul_general:
        ld      A, FPA+3
        xor     A, 3, P3
        and     A, =X'80
        st      A, SG
        ld      EA, 2, P3
        sr      EA
        xch     A, E
        and     A, =X'3F
        xch     A, E
        and     A, =X'C0
        st      EA, EXP         ; B's exponent*2^6
        or      A, E
        bz      fmul_g_zero
        ld      EA, FPA+2
        sr      EA
        xch     A, E
        and     A, =X'3F
        xch     A, E
        and     A, =X'C0
        st      EA, TMP         ; A's
        or      A, E
        bz      fmul_g_zero
        ld      EA, TMP
        add     EA, EXP
        sub     EA, =127<<6
        st      EA, EXP         ; for a product below 2^31
        ld      EA, 1, P3
        xch     A, E
        and     A, =X'7F
        xch     A, E
        st      EA, TMP2        ; b1'
        ld      EA, FPA+1
        xch     A, E
        and     A, =X'7F
        xch     A, E
        st      EA, TMP         ; a1'
        ld      T, TMP2
        mpy     EA, T           ; a1'*b1'
        add     EA, =X'4000
        st      EA, R+2
        ld      EA, T
        st      EA, R
        ld      EA, FPA
        add     EA, 0, P3
        st      EA, U
        ld      A, S
        st      A, CO
        ld      A, FPA+2
        and     A, =X'7F
        st      A, U+2
        ld      A, 2, P3
        and     A, =X'7F
        add     A, U+2
        st      A, U+2
        ld      A, CO
        bp      fmul_g_u
        ild     A, U+2          ; U=fa+fb
fmul_g_u:
        ld      EA, U+1
        sr      EA
        add     EA, R+2
        st      EA, R+2         ; +U/2^9 to the high word
        ld      EA, U
        ld      T, =128
        mpy     EA, T
        ld      EA, T
        st      EA, MB          ; (U%2^9)*2^7 for the low word
        ld      EA, =0
        ld      A, 0, P3
        ld      T, TMP
        mpy     EA, T           ; a1'*b0
        st      A, MB+3
        ld      EA, T
        xch     A, E
        st      A, MB+2         ; /2^8
        ld      EA, =0
        ld      A, FPA
        ld      T, TMP2
        mpy     EA, T           ; a0*b1'
        st      A, TMP+1
        ld      EA, T
        xch     A, E
        st      A, TMP          ; /2^8
        ld      EA, TMP
        add     EA, MB+2        ; the two below 2^15 each
        add     EA, MB
        st      EA, TMP
        ld      A, S
        bp      fmul_g_lo
        ild     A, R+2
        bnz     fmul_g_lo
        ild     A, R+3
fmul_g_lo:
        ld      EA, TMP
        add     EA, R
        st      EA, R
        ld      A, S
        bp      fmul_g_norm
        ild     A, R+2
        bnz     fmul_g_norm
        ild     A, R+3
fmul_g_norm:
        ld      A, R+3
        bp      fmul_g_shift
        ld      EA, EXP         ; 2^31 and above
        add     EA, =X'40
        st      EA, EXP
        bra     fmul_g_range
fmul_g_shift:                   ; one place left
        ld      EA, R+2
        sl      EA
        st      EA, MB+2
        ld      EA, R+1
        sl      EA
        st      EA, MB+1
        ld      EA, R
        sl      EA
        xch     A, E
        st      A, R+1
        ld      EA, MB+2
        st      EA, R+2
fmul_g_range:
        ld      EA, EXP
        xch     A, E
        bp      fmul_g_pos
        jmp     fmul_zero       ; exponent<0
fmul_g_pos:
        or      A, E
        bnz     fmul_g_nz
        jmp     fmul_zero       ; exponent=0
fmul_g_nz:
        ld      EA, EXP
        sub     EA, =255<<6
        xch     A, E
        bp      fmul_g_clamp    ; exponent>=FF
        ld      EA, EXP
        sl      EA              ; E=exponent>>1, A=exponent bit 0
        xor     A, =X'80
        xor     A, R+3          ; for the hidden bit
        xch     A, E
        or      A, SG
        xch     A, E
        st      EA, FPA+2
        ld      EA, R+1
        st      EA, FPA
        ret
fmul_g_clamp:
        ld      EA, =X'FFFF
        st      EA, FPA
        ld      A, SG
        or      A, =X'7F
        ld      E, A
        ld      A, =X'7F
        st      EA, FPA+2
        ret
