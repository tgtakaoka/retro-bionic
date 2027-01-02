;;; -*- mode: asm; mode: flyspell-prog; -*-

;;; Our own fast floating point, in the spirit of MC68343 FFP: single
;;; precision in the IEEE layout, but no rounding (mantissas truncate),
;;; no NaN, infinity or denormals (a biased exponent of 0 is zero) and
;;; no flags. A zero result is +0, overflow clamps to the largest float
;;; of the sign (7F7FFFFF), so no result has exponent FF and no operand
;;; should, and underflow gives +0. FMUL drops the low by low partial
;;; product.
;;;
;;; In native mode with 16-bit registers. Products come from tables of
;;; quarter squares (qsquare.inc). A and the result are FPA, a float in
;;; the direct page, low byte first, and B is the float in bank 0 that X
;;; points to. With X=#FPA, FADD doubles and FMUL squares FPA faster
;;; than with a copy of it. Each entry may change A, X and Y and the
;;; working storage, $60 to $7F, which makes it not reentrant; FCMP
;;; keeps X and Y. D and the data bank must be 0, and decimal mode off.
;;; FPA and FFPW are in ffp_entry.inc.
;;;
;;; A mantissa is worked on as 32 bits, its hidden bit at the top and a
;;; guard byte at the bottom: FPA's in FAH:FAL, over FPA itself.
        longa   on
        longi   on

;;; Working storage
SG      =       FFPW            ; result sign, bit 15, and FADD's exponent
FAL     =       FPA-1           ; FPA's low mantissa byte and the guard
FAH     =       FPA+1           ; its two high bytes
EXP     =       FFPW+8          ; result exponent, in bits 14-7
EB      =       FFPW+10         ; B's exponent
MBL     =       FFPW+12         ; B's mantissa or the smaller
MBH     =       FFPW+14
TMP     =       FFPW+16
PS      =       FFPW+18         ; pointers to a multiplicand's row of QS
PD      =       FFPW+20         ;   and of QD
PL      =       FFPW+22         ; product, low word
PH      =       FFPW+24         ;   and high word, and a byte
B0      =       FFPW+28         ; twice B's low mantissa byte
B1      =       FFPW+30         ; twice its middle one

QX      =       QS^QD^$1FE      ; from QS+2*n to QD+2*(255-n)

fadd_b_zero:                    ; B is zero: A, or +0 for a zero A
        lda     FPA+2
        and     #$7F80
        beq     fadd_zero
        rts
fadd_a_zero:                    ; A is zero: B
        lda     0,X
        sta     FPA
        lda     SG
        sta     FPA+2
        rts

;;; A+A: one more in the exponent
fadd_double:
        lda     FPA+2
        sta     SG
        and     #$7F80
        beq     fadd_zero
        cmp     #$7F00
        bcs     fadd_clamp
        lda     FPA+2
        adc     #$0080          ; C=0
        sta     FPA+2
        rts

fadd_zero:
        stz     FPA
        stz     FPA+2
        rts
fadd_clamp:                     ; the largest float of SG
        lda     SG
        and     #$8000
        ora     #$7F7F
        sta     FPA+2
        lda     #$FFFF
        sta     FPA
        rts

;;; FPA=FPA-B
ffp_fsub:
        lda     2,X
        eor     #$8000          ; -B
        bra     fadd_b
;;; FPA=FPA+B
;;; The mantissa of the larger exponent goes to FAH:FAL, and the other
;;; to MBH:MBL, aligned by Y places.
ffp_fadd:
        cpx     #FPA
        beq     fadd_double
        lda     2,X
fadd_b:
        sta     SG              ; B's sign and exponent
        and     #$7F80
        beq     fadd_b_zero
        stz     MBL-1           ; no guard
        sta     EB              ; over the other byte of it
        lda     FPA+2
        and     #$7F80
        beq     fadd_a_zero
        sta     EXP
        lda     0,X
        sta     MBL+1
        lda     1,X
        ora     #$8000
        sta     MBH
        stz     FAL-1           ; no guard
        ldx     FPA+2           ; A's sign and exponent
        txa
        eor     SG
        sta     TMP             ; bit 15: the signs differ
        lda     FAH
        ora     #$8000
        sta     FAH
        sec
        lda     EXP
        sbc     EB              ; the exponent difference
        bcc     fadd_swap
        stx     SG
        asl     A
        xba
        tay
        bra     fadd_ordered
fadd_swap:                      ; B is larger
        eor     #$FFFF
        inc     A
        asl     A
        xba
        tay
        lda     FAL
        ldx     MBL
        sta     MBL
        stx     FAL
        lda     FAH
        ldx     MBH
        sta     MBH
        stx     FAH
fadd_ordered:
        cpy     #8
        bcc     fadd_bits
        cpy     #16
        bcc     fadd_byte
        cpy     #25
        bcs     fadd_lost
        lda     MBH             ; a word right
        sta     MBL
        stz     MBH
        tya
        sbc     #16-1           ; C=0
        tay
        cpy     #8
        bcc     fadd_bits
fadd_byte:                      ; a byte right
        lda     MBL+1
        sta     MBL
        lda     MBH+1
        and     #$00FF
        sta     MBH
        tya
        sec
        sbc     #8
        tay
fadd_bits:
        lda     MBH
        cpy     #0
        beq     fadd_aligned
fadd_bit:
        lsr     A
        ror     MBL
        dey
        bne     fadd_bit
        sta     MBH
fadd_aligned:
        bit     TMP
        bmi     fadd_sub
        tay
        clc
        lda     FAL
        adc     MBL
        sta     FAL
        tya
        adc     FAH
        bcc     fpack
        ror     A               ; carry out: one place right
        ror     FAL
        sta     FAH
        clc
        lda     SG
        adc     #$0080
        sta     SG
        asl     A
        cmp     #$FF00
        bcc     fpack_exp
        jmp     fadd_clamp
fadd_lost:                      ; the smaller is lost
        lda     FAH
;;; FPA=a float of SG's sign and exponent and the mantissa A:FAL, its top
;;; bit set
fpack:
        sta     FAH
fpack_exp:
        lda     SG
        eor     FPA+2
        and     #$FF80
        eor     FPA+2           ; FPA+2's low 7 bits
        sta     FPA+2
        rts

fadd_sub:
        sec
        lda     FAL
        sbc     MBL
        sta     FAL
        lda     FAH
        sbc     MBH
        bcs     fsub_norm
        eor     #$FFFF          ; the same exponents, B's mantissa larger
        tay
        sec
        lda     #0
        sbc     FAL
        sta     FAL
        tya
        adc     #0              ; C=1 if FAL was 0
        tay
        lda     SG
        eor     #$8000
        sta     SG
        tya
fsub_norm:
        ldy     #0              ; places left
        cmp     #0
        bmi     fpack           ; normalized
        bne     fsub_bit
        ldy     #16
        lda     FAL
        beq     fsub_zero       ; A=B
        stz     FAL
        bmi     fsub_normal
fsub_bit:
        iny
        asl     FAL
        rol     A
        bpl     fsub_bit
fsub_normal:
        sta     FAH
        tya
        xba
        lsr     A
        sta     TMP             ; the places as an exponent
        lda     SG
        and     #$7F80
        cmp     TMP
        bcc     fsub_zero       ; underflow
        beq     fsub_zero
        lda     SG
        sbc     TMP             ; C=1
        sta     SG
        bra     fpack_exp
fsub_zero:
        jmp     fadd_zero

fmul_zero:
        jmp     fadd_zero

;;; A*A: a2:a1*a2:a1 + 2*(a2:a1*a0)/2^8, five products
fmul_square:
        stz     SG
        lda     FPA+2
        and     #$7F80
        beq     fmul_zero
        asl     A
        sbc     #$3F80-1        ; C=0
        bcc     fmul_zero
        sta     EXP             ; the exponent of a product below 2^31
        lda     FPA
        and     #$00FF
        asl     A
        sta     B0
        lda     FPA+1
        and     #$00FF
        asl     A
        sta     B1
        tay
        ora     #QS
        sta     PS
        eor     #QX
        sta     PD
        lda     (PS),Y
        sec
        sbc     (PD),Y
        sta     TMP             ; a1*a1
        ldy     B0
        lda     (PS),Y          ; C=1
        sbc     (PD),Y
        xba
        and     #$00FF
        sta     PL              ; a1*a0/2^8
        stz     PH
        lda     FPA+2
        ora     #$0080
        and     #$00FF
        asl     A
        tax
        ora     #QS
        sta     PS
        eor     #QX
        sta     PD
        lda     (PS),Y
        sec
        sbc     (PD),Y          ; a2*a0
        clc
        adc     PL
        sta     PL
        ldy     B1
        lda     (PS),Y
        sec
        sbc     (PD),Y          ; a2*a1
        clc
        adc     PL+1
        sta     PL+1
        txy
        lda     (PS),Y
        sec
        sbc     (PD),Y
        tax                     ; a2*a2
        lda     PL
        asl     A
        rol     PH
        clc
        adc     TMP
        sta     PL
        txa
        adc     PH
        jmp     fmul_product

fmul_square_j:
        jmp     fmul_square
fmul_nothing:
        jmp     fadd_zero

;;; FPA=FPA*B
;;; With A's mantissa bytes a2:a1:a0 and B's b2:b1:b0, the product is
;;; a2:a1*b2:b1 + (a2:a1*b0 + a0*b2:b1)/2^8, each of the two last
;;; truncated: eight products, a0's first and a2's last, added up in
;;; PH:PL.
ffp_fmul:
        cpx     #FPA
        beq     fmul_square_j
        lda     2,X
        eor     FPA+2
        sta     SG              ; result sign
        lda     2,X
        and     #$7F80
        beq     fmul_nothing
        sta     EB
        lda     FPA+2
        and     #$7F80
        beq     fmul_nothing
        clc
        adc     EB
        sbc     #$3F80-1        ; C=0
        bcc     fmul_nothing
        sta     EXP             ; the exponent of a product below 2^31
        lda     0,X
        and     #$00FF
        asl     A
        sta     B0
        lda     1,X
        and     #$00FF
        asl     A
        sta     B1
        tay
        lda     2,X
        ora     #$0080
        and     #$00FF
        asl     A
        tax                     ; X=twice b2
        ;; a0*b2:b1/2^8
        lda     FPA
        and     #$00FF
        asl     A
        ora     #QS
        sta     PS
        eor     #QX
        sta     PD
        lda     (PS),Y
        sec
        sbc     (PD),Y          ; a0*b1
        xba
        and     #$00FF
        sta     PL
        txy
        lda     (PS),Y          ; C=1
        sbc     (PD),Y          ; a0*b2
        clc
        adc     PL
        sta     PL
        ;; a1*b2:b1+a1*b0/2^8
        lda     FPA+1
        and     #$00FF
        asl     A
        ora     #QS
        sta     PS
        eor     #QX
        sta     PD
        ldy     B0
        lda     (PS),Y
        sec
        sbc     (PD),Y          ; a1*b0
        xba
        and     #$00FF
        clc
        adc     PL
        sta     PL
        ldy     B1
        lda     (PS),Y
        sec
        sbc     (PD),Y          ; a1*b1
        clc
        adc     PL
        sta     PL
        lda     #0
        rol     A
        sta     PH
        txy
        lda     (PS),Y
        sec
        sbc     (PD),Y          ; a1*b2
        clc
        adc     PL+1
        sta     PL+1
        ;; a2*b2:b1:b0
        lda     FPA+2
        ora     #$0080
        and     #$00FF
        asl     A
        ora     #QS
        sta     PS
        eor     #QX
        sta     PD
        ldy     B0
        lda     (PS),Y
        sec
        sbc     (PD),Y          ; a2*b0
        clc
        adc     PL
        sta     PL
        bcc     fmul_a2b1
        inc     PH
fmul_a2b1:
        ldy     B1
        lda     (PS),Y
        sec
        sbc     (PD),Y          ; a2*b1
        clc
        adc     PL+1
        sta     PL+1
        bcc     fmul_a2b2
        inc     PH+1
        clc
fmul_a2b2:
        txy
        lda     (PS),Y          ; C=0
        sbc     (PD),Y          ; a2*b2-1, never negative
        adc     PH              ; C=1
;;; A:PL the product, from 2^30
fmul_product:
        bmi     fmul_normal
        asl     PL
        rol     A
        tay
        lda     EXP
        bra     fmul_pack
fmul_normal:
        tay
        clc
        lda     EXP
        adc     #$0080
;;; FPA=a float of SG, the exponent A, if in range, and the mantissa
;;; Y:PL, its top bit set
fmul_pack:
        beq     fmul_zero_j     ; exponent 0
        cmp     #$7F80
        bcs     fmul_clamp
        sta     EXP
        lda     PL+1
        sta     FPA
        sty     FAH
;;; FPA=a float of SG's sign, the exponent EXP and FPA's mantissa
fpack_sign:
        lda     FPA+2
        and     #$007F
        ora     EXP
        ldy     SG
        bpl     fpack_exit
        ora     #$8000
fpack_exit:
        sta     FPA+2
        rts
fmul_zero_j:
        jmp     fadd_zero
fmul_clamp:
        jmp     fadd_clamp

;;; FPA=FPA/B; B=0 clamps, then A=0 gives 0
;;; Restoring division of the 24-bit mantissas, one quotient bit a step,
;;; the remainder in TMP:Y and the quotient in PL, its high byte first.
ffp_fdiv:
        lda     2,X
        eor     FPA+2
        sta     SG              ; result sign
        lda     2,X
        and     #$7F80
        beq     fmul_clamp      ; B=0
        sta     EB
        lda     FPA+2
        and     #$7F80
        beq     fmul_zero_j     ; A=0
        clc
        adc     #$3F80
        sec
        sbc     EB              ; exponent difference+127
        bcc     fmul_zero_j
        sta     EXP
        lda     0,X
        sta     MBL
        lda     2,X
        ora     #$0080
        and     #$00FF
        sta     MBH
        ldy     FPA
        lda     FPA+2
        ora     #$0080
        and     #$00FF
        sta     TMP
        stz     PH              ; no high byte yet
        lda     #$0100
        sta     PL              ; 8 bits after a 1
        cpy     MBL
        lda     TMP
        sbc     MBH
        bcs     fdiv_loop       ; B's mantissa<=A's
        lda     EXP
        sbc     #$0080-1        ; C=0
        bcc     fmul_zero_j
        sta     EXP
fdiv_shift:
        tya
        asl     A
        tay
        rol     TMP
fdiv_loop:
        tya
        sec
        sbc     MBL
        tax
        lda     TMP
        sbc     MBH
        bcc     fdiv_bit        ; C=0: no quotient bit
        sta     TMP
        txy
fdiv_bit:
        rol     PL
        bcc     fdiv_shift
        lda     PH
        bne     fdiv_done
        lda     PL              ; the high byte
        sta     PH
        lda     #1
        sta     PL              ; 16 bits after a 1
        bra     fdiv_shift
fdiv_done:
        lda     EXP
        beq     fdiv_zero       ; exponent 0
        cmp     #$7F80
        bcs     fdiv_clamp
        lda     PL
        sta     FPA
        lda     PH
        sta     FPA+2
        jmp     fpack_sign
fdiv_zero:
        jmp     fadd_zero
fdiv_clamp:
        jmp     fadd_clamp

;;; Compare FPA with B: A, N and Z are those of -1, 0 or 1 for A<B, A=B
;;; or A>B, for BMI and BEQ. Any float of exponent 0 is zero. X and Y
;;; are kept.
ffp_fcmp:
        lda     FPA+2
        ora     2,X
        and     #$7F80
        beq     fcmp_eq         ; both zero
        lda     FPA+2
        eor     2,X
        bmi     fcmp_signs
        lda     FPA+2
        cmp     2,X
        bne     fcmp_order
        lda     FPA
        cmp     0,X
        beq     fcmp_eq
fcmp_order:                     ; C=1 if A's magnitude is the larger
        ror     A
        eor     FPA+2
        bpl     fcmp_lt
fcmp_gt:
        lda     #1
        rts
fcmp_signs:
        lda     FPA+2
        bpl     fcmp_gt
fcmp_lt:
        lda     #$FFFF
        rts
fcmp_eq:
        lda     #0
        rts

;;; FPA=float(A)
ffp_flti:
        sta     SG
        stz     FPA
        ldx     #142            ; the exponent of A*2^-16
        cmp     #0
        beq     flti_zero
        bpl     flti_loop
        eor     #$FFFF
        inc     A
        bmi     flti_pack
flti_loop:
        dex
        asl     A
        bpl     flti_loop
flti_pack:
        sta     FAH
;;; The sign SG, the exponent X and FPA's mantissa
flt_exp:
        txa
        xba
        lsr     A
        sta     EXP
        jmp     fpack_sign
flti_zero:
        sta     FPA+2
        rts

;;; FPA=-FPA as a long
fneg32:
        sec
        lda     #0
        sbc     FPA
        sta     FPA
        lda     #0
        sbc     FPA+2
        sta     FPA+2
        rts

;;; FPA=float(FPA as a long)
ffp_fltl:
        lda     FPA+2
        sta     SG
        bpl     fltl_pos
        jsr     fneg32
fltl_pos:
        ldx     #158            ; the exponent of FPA*2^-32
        lda     FPA+2
        bne     fltl_bits
        lda     FPA
        beq     fltl_exit       ; +0
        stz     FPA             ; a word left
        ldx     #158-16
        cmp     #0
fltl_bits:
        bmi     fltl_pack
fltl_loop:
        dex
        asl     FPA
        rol     A
        bpl     fltl_loop
fltl_pack:
        tay
        lda     FPA+1
        sta     FPA
        sty     FAH
        bra     flt_exp
fltl_exit:
        rts

;;; A=int(FPA), truncated toward zero, clamped
ffp_fixi:
        lda     FPA+2
        and     #$7F80
        cmp     #127<<7
        bcc     fixi_zero       ; |A|<1
        cmp     #142<<7
        bcs     fixi_clamp
        asl     A
        xba
        eor     #$FFFF
        sec
        adc     #142
        tay                     ; 1 to 15 places right
        lda     FAH
        ora     #$8000          ; the high 16 bits of the mantissa
fixi_loop:
        lsr     A
        dey
        bne     fixi_loop
        ldy     FPA+2
        bpl     fixi_exit
        eor     #$FFFF
        inc     A
fixi_exit:
        rts
fixi_zero:
        lda     #0
        rts
fixi_clamp:
        lda     #$7FFF
        ldy     FPA+2
        bpl     fixi_exit
        inc     A
        rts

;;; FPA=long(FPA), truncated toward zero, clamped
ffp_fixl:
        lda     FPA+2
        sta     SG
        and     #$7F80
        cmp     #127<<7
        bcc     fixl_zero       ; |A|<1
        cmp     #158<<7
        bcs     fixl_clamp
        asl     A
        xba
        eor     #$FFFF
        sec
        adc     #158
        tay                     ; 1 to 31 places right
        lda     FAH
        ora     #$8000
        tax
        lda     FPA
        xba
        and     #$FF00
        sta     FPA
        txa                     ; A:FPA the mantissa*2^8
        cpy     #16
        bcc     fixl_bits
        sta     FPA             ; a word right
        tya
        sbc     #16             ; C=1
        tay
        lda     #0
        cpy     #0
fixl_bits:
        beq     fixl_sign
fixl_loop:
        lsr     A
        ror     FPA
        dey
        bne     fixl_loop
fixl_sign:
        sta     FPA+2
        lda     SG
        bpl     fixl_exit
        jmp     fneg32
fixl_exit:
        rts
fixl_zero:
        jmp     fadd_zero
fixl_clamp:
        ldx     #$FFFF
        ldy     #$7FFF
        lda     SG
        bpl     fixl_clamped
        inx
        iny
fixl_clamped:
        stx     FPA
        sty     FPA+2
        rts
