;;; -*- mode: asm; mode: flyspell-prog; -*-

;;; Our own fast floating point, in the spirit of MC68343 FFP: single
;;; precision in the IEEE layout, but no rounding (mantissas truncate),
;;; no NaN, infinity or denormals (a biased exponent of 0 is zero) and
;;; no flags. A zero result is +0, overflow clamps to the largest float
;;; of the sign (7F7FFFFF), so no result has exponent FF and no operand
;;; should, and underflow gives +0. FMUL drops the low by low partial
;;; product.
;;;
;;; A and the result are FPA, a float in the direct page, and B is the
;;; float X points to, which may be FPA itself. Each entry may change
;;; D and X and the working storage from FFPW to $7F, which makes it
;;; not reentrant; FCMP keeps D and X. FPA and FFPW are in
;;; ffp_entry.inc.

;;; Working storage
FB:     equ     FFPW            ; B, 4 bytes
MB:     equ     FFPW+4          ; the smaller mantissa aligned, 4 bytes
EXP:    equ     FFPW+8          ; result exponent
SG:     equ     FFPW+9          ; result sign, bit 7
GD:     equ     FFPW+10         ; guard byte of a difference
TMP:    equ     FFPW+11         ; 2 bytes
PR:     equ     FFPW+13         ; product, 4 bytes
A2:     equ     FFPW+17         ; A's high mantissa byte with its hidden bit
B2:     equ     FFPW+18         ; B's
B1:     equ     FFPW+19         ; B's two low mantissa bytes
EW:     equ     FFPW+21         ; result exponent, 2 bytes
EA:     equ     FFPW+23         ; A's exponent

;;; FPA=FPA-B
ffp_fsub:
        ldd     2,x
        std     FB+2
        ldd     0,x
        eora    #$80            ; -B
        bra     fadd_b
;;; FPA=FPA+B
;;; Mantissas add as 32 bits, the low byte a guard for what the smaller
;;; operand loses to its alignment. FPA becomes the larger operand, FB
;;; the smaller.
ffp_fadd:
        ldd     2,x
        std     FB+2
        ldd     0,x
fadd_b:
        std     FB              ; B, read before FPA is written
        asld                    ; A=B's exponent
        tsta
        beq     fadd_b_zero
        staa    EXP             ; the result exponent if B is larger
        ldd     FPA
        asld                    ; A=A's exponent
        tsta
        beq     fadd_a_zero
        tab
        suba    EXP             ; A=exponent difference
        bcs     fadd_b_larger
        stab    EXP             ; A's
        bra     fadd_ordered
fadd_b_larger:
        nega
        xgdy                    ; swap, the difference kept in Y
        ldd     FPA
        ldx     FB
        std     FB
        stx     FPA
        ldd     FPA+2
        ldx     FB+2
        std     FB+2
        stx     FPA+2
        xgdy
fadd_ordered:
        cmpa    #25
        bhs     fadd_rts        ; the smaller is lost
        ldab    FPA
        eorb    FB
        bmi     fadd_diff
        ldx     #fadd_add_shifts ; a sum
        bra     fadd_signed
fadd_diff:
        tsta
        bne     fadd_diff_x
        ldd     FPA+1           ; the same exponents: the larger mantissa
        subd    FB+1            ; to FPA
        bhi     fadd_diff0
        blo     fadd_swap0
        ldaa    FPA+3
        cmpa    FB+3
        bhs     fadd_diff0
fadd_swap0:
        ldd     FPA
        ldx     FB
        std     FB
        stx     FPA
        ldd     FPA+2
        ldx     FB+2
        std     FB+2
        stx     FPA+2
fadd_diff0:
        clra
fadd_diff_x:
        ldx     #fadd_sub_shifts ; a difference
fadd_signed:
        ldab    FPA
        andb    #$80
        stab    SG              ; result sign
        tab
        andb    #7
        aslb
        abx
        ldx     0,x             ; X=bit shifts
        cmpa    #8
        bhs     fadd_bytes
        ldaa    FB+3            ; m0:0
        clrb
        std     MB+2
        ldaa    FB+1
        oraa    #$80
        ldab    FB+2            ; m2:m1
        jmp     0,x
fadd_b_zero:                    ; B is zero: A, or +0 for a zero A
        ldd     FPA
        asld
        tsta
        bne     fadd_rts
fadd_zero:
        clra
        clrb
        std     FPA
        std     FPA+2
fadd_rts:
        rts
fadd_a_zero:                    ; A is zero: B
        ldd     FB
        std     FPA
        ldd     FB+2
        std     FPA+2
        rts
fadd_bytes:
        cmpa    #16
        bhs     fadd_bytes2
        ldd     FB+2            ; m1:m0
        std     MB+2
        ldab    FB+1
        orab    #$80
        clra                    ; 0:m2
        jmp     0,x
fadd_bytes2:
        cmpa    #24
        bhs     fadd_bytes3
        ldaa    FB+1
        oraa    #$80
        ldab    FB+2            ; m2:m1
        std     MB+2
        clra
        clrb
        jmp     0,x
fadd_bytes3:
        ldab    FB+1
        orab    #$80
        clra                    ; 0:m2
        std     MB+2
        clrb
        jmp     0,x

;;; A sum drops the guard byte, so its shifts leave MB+3 alone.
fadd_add_shifts:
        fdb     fadd_add_aligned,fadd_add1,fadd_add2,fadd_add3
        fdb     fadd_add4,fadd_add5,fadd_add6,fadd_add7
fadd_sub_shifts:
        fdb     fadd_sub_aligned,fadd_sub1,fadd_sub2,fadd_sub3
        fdb     fadd_sub4,fadd_sub5,fadd_sub6,fadd_sub7

fadd_add7:
        lsrd
        ror     MB+2
fadd_add6:
        lsrd
        ror     MB+2
fadd_add5:
        lsrd
        ror     MB+2
fadd_add4:
        lsrd
        ror     MB+2
fadd_add3:
        lsrd
        ror     MB+2
fadd_add2:
        lsrd
        ror     MB+2
fadd_add1:
        lsrd
        ror     MB+2
fadd_add_aligned:
        std     MB
        ldab    FPA+3
        addb    MB+2
        stab    FPA+3
        ldaa    FPA+1
        oraa    #$80
        ldab    FPA+2
        adcb    MB+1
        adca    MB
        bcc     fadd_pack
        rora                    ; carry out: one place right
        rorb
        ror     FPA+3
        std     MB
        ldaa    EXP
        inca
        cmpa    #$FF
        beq     fadd_clamp      ; exponent FF
        staa    EXP
        ldd     MB
;;; D:FPA+3 the mantissa, its top bit set
fadd_pack:
        stab    FPA+2
        tab
        aslb                    ; the hidden bit out
        ldaa    EXP
        lsra
        rorb                    ; exponent bit 0
        oraa    SG
        std     FPA
        rts
fadd_clamp:
        ldaa    SG
        oraa    #$7F
        ldab    #$7F
        std     FPA
        ldd     #$FFFF
        std     FPA+2
        rts

fadd_sub7:
        lsrd
        ror     MB+2
        ror     MB+3
fadd_sub6:
        lsrd
        ror     MB+2
        ror     MB+3
fadd_sub5:
        lsrd
        ror     MB+2
        ror     MB+3
fadd_sub4:
        lsrd
        ror     MB+2
        ror     MB+3
fadd_sub3:
        lsrd
        ror     MB+2
        ror     MB+3
fadd_sub2:
        lsrd
        ror     MB+2
        ror     MB+3
fadd_sub1:
        lsrd
        ror     MB+2
        ror     MB+3
fadd_sub_aligned:
        std     MB
fadd_sub:
        clra
        suba    MB+3
        staa    GD
        ldaa    FPA+3
        sbca    MB+2
        staa    FPA+3
        ldaa    FPA+1
        oraa    #$80
        ldab    FPA+2
        sbcb    MB+1
        sbca    MB
        bmi     fadd_pack       ; normalized
        ldx     #0              ; X=places left
        tsta
        bne     fadd_norm_bits
        tstb
        bne     fadd_norm_byte
        ldaa    FPA+3
        oraa    GD
        beq     fadd_underflow  ; A=B
        clra
fadd_norm_byte:                 ; a byte left
        tba
        psha
        ldaa    FPA+3
        ldab    GD
        stab    FPA+3
        clr     GD
        tab
        pula
        inx
        inx
        inx
        inx
        inx
        inx
        inx
        inx
        tsta
        beq     fadd_norm_byte
        bmi     fadd_norm_done
fadd_norm_bits:
        inx
        asl     GD
        rol     FPA+3
        rolb
        rola
        bpl     fadd_norm_bits
fadd_norm_done:
        std     MB
        stx     TMP
        ldaa    EXP
        suba    TMP+1
        bls     fadd_underflow  ; exponent<=0
        staa    EXP
        ldd     MB
        jmp     fadd_pack
fadd_underflow:
        jmp     fadd_zero

;;; FPA=FPA*B
;;; With A's mantissa bytes a2:a1:a0 and B's b2:b1:b0, the product is
;;; a2:a1*b2:b1 + (a2:a1*b0 + a0*b2:b1)/2^8, each of the two last
;;; truncated, eight MULs, or five for a square.
ffp_fmul:
        ldd     0,x
        subd    FPA
        bne     fmul_general_j
        ldd     2,x
        subd    FPA+2
        beq     fmul_square
fmul_general_j:
        jmp     fmul_general
fmul_sq_clamp:
        ldd     #$7F7F
        std     FPA
        ldd     #$FFFF
        std     FPA+2
        rts
fmul_zero:
        clra
        clrb
        std     FPA
        std     FPA+2
        rts
fmul_square:
;;; A*A: a2:a1*a2:a1 + 2*(a2:a1*a0)/2^8, its exponent 2*e-126 for a
;;; product from 2^31 or 2*e-127 below; e from 64 to 190 keeps both
;;; from 1 to 254.
        ldd     FPA
        asld                    ; A=exponent
        cmpa    #64
        blo     fmul_zero       ; underflow
        cmpa    #190
        bhi     fmul_sq_clamp   ; overflow
        staa    EA
        lsrb
        orab    #$80
        stab    A2
        tba
        mul                     ; a2*a2
        std     PR
        ldaa    FPA+2
        ldab    FPA+3
        mul                     ; a1*a0
        tab
        clra
        std     PR+2
        ldaa    A2
        ldab    FPA+3
        mul                     ; a2*a0
        addd    PR+2
        asld
        std     PR+2
        bcc     fmul_sq_a1
        inc     PR+1
        bne     fmul_sq_a1
        inc     PR
fmul_sq_a1:
        ldaa    FPA+2
        tab
        mul                     ; a1*a1
        addd    PR+2
        std     PR+2
        bcc     fmul_sq_mid
        inc     PR+1
        bne     fmul_sq_mid
        inc     PR
fmul_sq_mid:
        ldaa    A2
        ldab    FPA+2
        mul                     ; a2*a1
        asld
        bcc     fmul_sq_mid2
        inc     PR
fmul_sq_mid2:
        addd    PR+1
        std     PR+1
        bcc     fmul_sq_pack
        inc     PR
fmul_sq_pack:
        ldd     PR
        bmi     fmul_sq_normal
        asl     PR+3            ; 2*e-127: exponent bit 0 set
        rol     PR+2
        rolb
        rola
        stab    FPA+2
        ldab    PR+2
        stab    FPA+3
        tab
        ldaa    EA
        suba    #64
        std     FPA
        rts
fmul_sq_normal:                 ; 2*e-126: exponent bit 0 clear
        stab    FPA+2
        ldab    PR+2
        stab    FPA+3
        anda    #$7F
        tab
        ldaa    EA
        suba    #63
        std     FPA
        rts

;;; A*B
fmul_gzero:
        jmp     fmul_zero
fmul_general:
        ldd     0,x
        asld                    ; A=B's exponent
        tsta
        beq     fmul_gzero
        staa    EW+1
        lsrb
        orab    #$80
        stab    B2
        ldd     2,x
        std     B1
        ldaa    0,x
        eora    FPA
        anda    #$80
        staa    SG              ; result sign
        ldd     FPA
        asld                    ; A=A's exponent
        tsta
        beq     fmul_gzero
        lsrb
        orab    #$80
        stab    A2
        tab
        clra
        addb    EW+1
        adca    #0
        subd    #127
        std     EW              ; result exponent if the product is below 2^31
        ldaa    A2
        ldab    B2
        mul                     ; a2*b2
        std     PR
        ldaa    FPA+2
        ldab    B1
        mul                     ; a1*b1
        std     PR+2
        ldaa    A2
        ldab    B1
        mul                     ; a2*b1
        addd    PR+1
        std     PR+1
        bcc     fmul_mid
        inc     PR
fmul_mid:
        ldaa    FPA+2
        ldab    B2
        mul                     ; a1*b2
        addd    PR+1
        std     PR+1
        bcc     fmul_low
        inc     PR
fmul_low:
        ldaa    FPA+2
        ldab    B1+1
        mul                     ; a1*b0
        staa    TMP+1
        ldaa    FPA+3
        ldab    B1
        mul                     ; a0*b1
        adda    TMP+1
        tab
        ldaa    #0
        rola
        std     TMP             ; the two high bytes
        ldaa    A2
        ldab    B1+1
        mul                     ; a2*b0
        addd    TMP
        std     TMP
        ldaa    FPA+3
        ldab    B2
        mul                     ; a0*b2
        addd    TMP
        bcc     fmul_low16
        inc     PR+1
        bne     fmul_low16
        inc     PR
fmul_low16:
        addd    PR+2
        std     PR+2
        bcc     fmul_product
        inc     PR+1
        bne     fmul_product
        inc     PR
fmul_product:
        ldd     PR
        bmi     fmul_normal
        asl     PR+3
        rol     PR+2
        rolb
        rola
        std     PR
        ldd     EW
        bra     fmul_range
fmul_normal:
        ldd     EW
        addd    #1
fmul_range:
        ble     fmul_underflow  ; exponent<=0
        cpd     #255
        bge     fmul_overflow   ; exponent>=FF
        ldx     PR+1
        stx     FPA+2
        tba
        ldab    PR
        aslb                    ; the hidden bit out
        lsra
        rorb                    ; exponent bit 0
        oraa    SG
        std     FPA
        rts
fmul_underflow:
        jmp     fmul_zero
fmul_overflow:
        ldaa    SG
        oraa    #$7F
        ldab    #$7F
        std     FPA
        ldd     #$FFFF
        std     FPA+2
        rts
