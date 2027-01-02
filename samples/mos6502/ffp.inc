;;; -*- mode: asm; mode: flyspell-prog; -*-

;;; Our own fast floating point, in the spirit of MC68343 FFP: single
;;; precision in the IEEE layout, but no rounding (mantissas truncate),
;;; no NaN, infinity or denormals (a biased exponent of 0 is zero) and
;;; no flags. A zero result is +0, overflow clamps to the largest float
;;; of the sign (7F7FFFFF), so no result has exponent FF and no operand
;;; should, and underflow gives +0. FMUL drops the low by low partial
;;; product.
;;;
;;; In NMOS 6502 code, for its CMOS successors too. Products come from
;;; tables of quarter squares (qsquare.inc). A and the result are FPA, a
;;; float in the zero page, low byte first, and B is the float in the
;;; zero page that X points to. With X=#FPA, FADD doubles and FMUL
;;; squares FPA faster than with a copy of it. Each entry may change A,
;;; X and Y and the working storage from FFPW to $7F, which makes it not
;;; reentrant; FCMP keeps X and Y. D must be clear. FPA and FFPW are in
;;; ffp_entry.inc.

;;; Working storage
SG      =       FFPW            ; result sign, bit 7
EXP     =       FFPW+1          ; result exponent
EB      =       FFPW+2          ; B's exponent
GD      =       FFPW+3          ; guard byte below MB, then below FPA
MB      =       FFPW+4          ; B's mantissa or the smaller, 3 bytes
TMP     =       FFPW+7          ; 2 bytes
QB      =       FFPW+9          ; quotient bits
PR      =       FFPW+10         ; quotient or integer, 3 bytes
M2      =       FFPW+13         ; A's high mantissa byte with its hidden bit
N2      =       FFPW+14         ; B's
P0      =       FFPW+15         ; product below FPA's three bytes
PSL     =       FFPW+16         ; pointers to a multiplicand's row of QSL,
PSH     =       FFPW+18         ;   of QSH,
PDL     =       FFPW+20         ;   of QDL
PDH     =       FFPW+22         ;   and of QDH

fadd_b_zero:                    ; B is zero: A, or +0 for a zero A
        lda     FPA+2
        asl     A
        lda     FPA+3
        rol     A
        beq     fadd_zero
        rts
fadd_a_zero:                    ; A is zero: B
        lda     0,X
        sta     FPA
        lda     1,X
        sta     FPA+1
        lda     2,X
        sta     FPA+2
        lda     SG
        sta     FPA+3
        rts

;;; A+A: one more in the exponent
fadd_double:
        lda     FPA+2
        asl     A
        lda     FPA+3
        sta     SG
        rol     A
        beq     fadd_zero
        cmp     #$FE
        bcs     fadd_clamp
        lda     FPA+2
        adc     #$80            ; C=0
        sta     FPA+2
        bcc     fadd_double_exit
        inc     FPA+3
fadd_double_exit:
        rts

fadd_zero:
        lda     #0
        sta     FPA
        sta     FPA+1
        sta     FPA+2
        sta     FPA+3
        rts
fadd_clamp:                     ; the largest float of SG
        lda     SG
        ora     #$7F
        sta     FPA+3
        lda     #$7F
        sta     FPA+2
        lda     #$FF
        sta     FPA+1
        sta     FPA
        rts

;;; FPA=FPA-B
ffp_fsub:
        lda     3,X
        eor     #$80            ; -B
        jmp     fadd_b
;;; FPA=FPA+B
;;; The mantissa of the larger exponent goes to FPA, and the other to MB,
;;; aligned by X places. A sum needs no guard byte; a difference takes
;;; GD, what MB loses to its alignment.
ffp_fadd:
        cpx     #FPA
        beq     fadd_double
        lda     3,X
fadd_b:
        sta     SG              ; B's sign
        lda     2,X
        asl     A
        lda     SG
        rol     A               ; A=B's exponent
        beq     fadd_b_zero
        sta     EB
        lda     FPA+2
        asl     A
        lda     FPA+3
        rol     A               ; A=A's exponent
        beq     fadd_a_zero
        sta     EXP
        lda     0,X
        sta     MB
        lda     1,X
        sta     MB+1
        lda     2,X
        ora     #$80
        sta     MB+2
        lda     FPA+2
        ora     #$80
        sta     FPA+2
        lda     FPA+3
        eor     SG
        sta     TMP             ; bit 7: the signs differ
        sec
        lda     EXP
        sbc     EB              ; A=exponent difference
        bcc     fadd_swap
        ldy     FPA+3
        sty     SG
        tax
        bcs     fadd_ordered    ; always branch
fadd_swap:                      ; B is larger
        eor     #$FF
        adc     #1              ; C=0
        tax
        lda     EB
        sta     EXP
        lda     FPA
        ldy     MB
        sta     MB
        sty     FPA
        lda     FPA+1
        ldy     MB+1
        sta     MB+1
        sty     FPA+1
        lda     FPA+2
        ldy     MB+2
        sta     MB+2
        sty     FPA+2
fadd_ordered:
        lda     TMP
        bmi     fadd_sub

;;; The same signs: FPA+MB
fadd_bytes:
        cpx     #8
        bcc     fadd_bits
        cpx     #25
        bcs     fadd_lost
        lda     MB+1            ; a byte right
        sta     MB
        lda     MB+2
        sta     MB+1
        lda     #0
        sta     MB+2
        txa
        sbc     #8-1            ; C=0
        tax
        bcs     fadd_bytes      ; always branch
fadd_bits:
        lda     MB+2
        cpx     #0
        beq     fadd_aligned
fadd_bit:
        lsr     A
        ror     MB+1
        ror     MB
        dex
        bne     fadd_bit
fadd_aligned:
        tay
        clc
        lda     FPA
        adc     MB
        sta     FPA
        lda     FPA+1
        adc     MB+1
        sta     FPA+1
        tya
        adc     FPA+2
        ldx     EXP
        bcc     fpack
        ror     A               ; carry out: one place right
        ror     FPA+1
        ror     FPA
        inx
        cpx     #$FF
        bne     fpack
        jmp     fadd_clamp
fadd_lost:                      ; the smaller is lost
        ldx     EXP
        lda     FPA+2
;;; FPA=a float of SG, the exponent X and the mantissa A:FPA+1:FPA, its
;;; top bit set
fpack:
        tay
        lda     SG
        asl     A
        txa
        ror     A               ; C=exponent bit 0
        sta     FPA+3
        tya
        bcs     fpack_exit
        and     #$7F
fpack_exit:
        sta     FPA+2
        rts

;;; The signs differ: FPA-MB
fadd_sub:
        lda     #0
        sta     GD
fsub_bytes:
        cpx     #8
        bcc     fsub_bits
        cpx     #25
        bcs     fadd_lost
        lda     MB              ; a byte right
        sta     GD
        lda     MB+1
        sta     MB
        lda     MB+2
        sta     MB+1
        lda     #0
        sta     MB+2
        txa
        sbc     #8-1            ; C=0
        tax
        bcs     fsub_bytes      ; always branch
fsub_bits:
        lda     MB+2
        cpx     #0
        beq     fsub_aligned
fsub_bit:
        lsr     A
        ror     MB+1
        ror     MB
        ror     GD
        dex
        bne     fsub_bit
        sta     MB+2
fsub_aligned:                   ; X=0
        sec
        txa
        sbc     GD
        sta     GD
        lda     FPA
        sbc     MB
        sta     FPA
        lda     FPA+1
        sbc     MB+1
        sta     FPA+1
        lda     FPA+2
        sbc     MB+2
        bcc     fsub_negate
fsub_norm:
        ldx     EXP
        tay
        bmi     fpack           ; normalized
        beq     fsub_byte
fsub_norm_bit:
        dex
        beq     fsub_zero       ; underflow
        asl     GD
        rol     FPA
        rol     FPA+1
        rol     A
        bpl     fsub_norm_bit
        bmi     fpack           ; always branch
fsub_byte:                      ; a byte left
        lda     FPA+1
        ora     FPA
        ora     GD
        beq     fsub_zero       ; A=B
fsub_norm_byte:
        txa
        sec
        sbc     #8
        bcc     fsub_zero
        beq     fsub_zero
        tax
        lda     FPA+1
        ldy     FPA
        sty     FPA+1
        ldy     GD
        sty     FPA
        ldy     #0
        sty     GD
        tay
        beq     fsub_norm_byte
        bpl     fsub_norm_bit
        jmp     fpack
fsub_zero:
        jmp     fadd_zero
fsub_negate:                    ; the same exponents, B's mantissa larger
        sta     FPA+2
        lda     SG
        eor     #$80
        sta     SG
        sec
        txa
        sbc     FPA
        sta     FPA
        txa
        sbc     FPA+1
        sta     FPA+1
        txa
        sbc     FPA+2
        jmp     fsub_norm

fmul_underflow:
        jmp     fadd_zero
fmul_overflow:
        jmp     fadd_clamp

;;; A*A: a2:a1*a2:a1 + 2*(a2:a1*a0)/2^8, five products
fmul_square:
        lda     #0
        sta     SG
        lda     FPA+2
        asl     A
        lda     FPA+3
        rol     A               ; A=exponent
        beq     fmul_underflow
        asl     A               ; C:A=its double
        bcs     fmul_sq_high
        sbc     #127-1          ; C=0
        bcc     fmul_underflow
        bcs     fmul_sq_exp     ; always branch
fmul_sq_high:
        sbc     #127
        bcs     fmul_overflow
fmul_sq_exp:
        sta     EXP             ; the exponent of a product below 2^31
        lda     #QSH>>8
        sta     PSH+1
        lda     #QDL>>8
        sta     PDL+1
        lda     #QDH>>8
        sta     PDH+1
        ldx     #QSL>>8
        stx     PSL+1
        lda     FPA+2
        ora     #$80
        sta     M2
        lda     FPA+1
        sta     PSL
        sta     PSH
        eor     #$FF
        sta     PDL
        sta     PDH
        ldy     FPA+1
        lda     (PSL),Y
        sec
        sbc     (PDL),Y
        sta     TMP
        lda     (PSH),Y
        sbc     (PDH),Y
        sta     TMP+1           ; a1*a1
        ldy     FPA
        lda     (PSL),Y
        cmp     (PDL),Y
        lda     (PSH),Y
        sbc     (PDH),Y
        sta     P0              ; a1*a0/2^8
        lda     M2
        sta     PSL
        sta     PSH
        eor     #$FF
        sta     PDL
        sta     PDH
        lda     (PSL),Y         ; C=1
        sbc     (PDL),Y
        tax
        lda     (PSH),Y
        sbc     (PDH),Y
        sta     FPA             ; a2*a0
        clc
        txa
        adc     P0
        sta     P0
        bcc     fmul_sq_a1
        inc     FPA
fmul_sq_a1:
        ldy     FPA+1
        sec
        lda     (PSL),Y
        sbc     (PDL),Y
        tax
        lda     (PSH),Y
        sbc     (PDH),Y
        sta     FPA+1           ; a2*a1
        clc
        txa
        adc     FPA
        sta     FPA
        bcc     fmul_sq_double
        inc     FPA+1
fmul_sq_double:
        ldy     M2
        sec
        lda     (PSL),Y
        sbc     (PDL),Y
        tax
        lda     (PSH),Y
        sbc     (PDH),Y
        sta     FPA+2           ; a2*a2
        asl     P0
        rol     FPA
        rol     FPA+1
        bcc     fmul_sq_sum
        inc     FPA+2
fmul_sq_sum:
        clc
        lda     P0
        adc     TMP
        sta     P0
        lda     FPA
        adc     TMP+1
        sta     FPA
        txa
        adc     FPA+1
        sta     FPA+1
        lda     FPA+2
        adc     #0
        jmp     fmul_product

fmul_zero:
        jmp     fadd_zero
fmul_clamp:
        jmp     fadd_clamp
fmul_square_j:
        jmp     fmul_square

;;; FPA=FPA*B
;;; With A's mantissa bytes a2:a1:a0 and B's b2:b1:b0, the product is
;;; a2:a1*b2:b1 + (a2:a1*b0 + a0*b2:b1)/2^8, each of the two last
;;; truncated: eight products, a0's first and a2's last, added up in P0
;;; and the bytes of FPA that they have used.
ffp_fmul:
        cpx     #FPA
        beq     fmul_square_j
        lda     3,X
        eor     FPA+3
        sta     SG              ; result sign
        lda     2,X
        asl     A
        lda     3,X
        rol     A               ; A=B's exponent
        beq     fmul_zero
        sta     EB
        lda     FPA+2
        asl     A
        lda     FPA+3
        rol     A               ; A=A's exponent
        beq     fmul_zero
        clc
        adc     EB
        bcs     fmul_high
        sbc     #127-1          ; C=0
        bcc     fmul_zero
        bcs     fmul_exp        ; always branch
fmul_high:
        sbc     #127
        bcs     fmul_clamp
fmul_exp:
        sta     EXP             ; the exponent of a product below 2^31
        lda     #QSL>>8
        sta     PSL+1
        lda     #QSH>>8
        sta     PSH+1
        lda     #QDL>>8
        sta     PDL+1
        lda     #QDH>>8
        sta     PDH+1
        lda     FPA+2
        ora     #$80
        sta     M2
        lda     2,X
        ora     #$80
        sta     N2
        ;; a0*b2:b1/2^8
        lda     FPA
        sta     PSL
        sta     PSH
        eor     #$FF
        sta     PDL
        sta     PDH
        ldy     1,X
        lda     (PSL),Y
        cmp     (PDL),Y
        lda     (PSH),Y
        sbc     (PDH),Y
        sta     P0              ; a0*b1/2^8
        ldy     N2
        lda     (PSL),Y         ; C=1
        sbc     (PDL),Y
        sta     TMP
        lda     (PSH),Y
        sbc     (PDH),Y
        sta     FPA             ; a0*b2
        clc
        lda     TMP
        adc     P0
        sta     P0
        bcc     fmul_a1
        inc     FPA
fmul_a1:
        ;; a1*b2:b1+a1*b0/2^8
        lda     FPA+1
        sta     PSL
        sta     PSH
        eor     #$FF
        sta     PDL
        sta     PDH
        ldy     0,X
        lda     (PSL),Y
        cmp     (PDL),Y
        lda     (PSH),Y
        sbc     (PDH),Y         ; a1*b0/2^8
        clc
        adc     P0
        sta     P0
        bcc     fmul_a1b1
        inc     FPA
fmul_a1b1:
        ldy     1,X
        sec
        lda     (PSL),Y
        sbc     (PDL),Y
        sta     TMP
        lda     (PSH),Y
        sbc     (PDH),Y         ; a1*b1
        tay
        clc
        lda     TMP
        adc     P0
        sta     P0
        tya
        adc     FPA
        sta     FPA
        lda     #0
        rol     A
        sta     FPA+1           ; the carry
        ldy     N2
        sec
        lda     (PSL),Y
        sbc     (PDL),Y
        sta     TMP
        lda     (PSH),Y
        sbc     (PDH),Y         ; a1*b2
        tay
        clc
        lda     TMP
        adc     FPA
        sta     FPA
        tya
        adc     FPA+1
        sta     FPA+1
        ;; a2*b2:b1:b0
        lda     M2
        sta     PSL
        sta     PSH
        eor     #$FF
        sta     PDL
        sta     PDH
        ldy     0,X
        sec
        lda     (PSL),Y
        sbc     (PDL),Y
        sta     TMP
        lda     (PSH),Y
        sbc     (PDH),Y         ; a2*b0
        tay
        clc
        lda     TMP
        adc     P0
        sta     P0
        tya
        adc     FPA
        sta     FPA
        lda     #0
        rol     A
        sta     FPA+2           ; the carry, for FPA+1
        ldy     1,X
        sec
        lda     (PSL),Y
        sbc     (PDL),Y
        sta     TMP
        lda     (PSH),Y
        sbc     (PDH),Y         ; a2*b1
        tay
        clc
        lda     TMP
        adc     FPA
        sta     FPA
        tya
        adc     FPA+2           ; 255 at most, so no carry out
        sta     TMP
        ldy     N2
        sec
        lda     (PSL),Y
        sbc     (PDL),Y
        tax
        lda     (PSH),Y
        sbc     (PDH),Y         ; a2*b2
        tay
        clc
        lda     TMP
        adc     FPA+1
        sta     FPA+1
        bcc     fmul_a2b2
        iny
        clc
fmul_a2b2:
        txa
        adc     FPA+1
        sta     FPA+1
        tya
        adc     #0
;;; A:FPA+1:FPA:P0 the product, from 2^30
fmul_product:
        bmi     fmul_normal
        asl     P0
        rol     FPA
        rol     FPA+1
        rol     A
        ldx     EXP
        beq     fmul_zero_j     ; exponent 0
        cpx     #$FF
        beq     fmul_clamp_j
        jmp     fpack
fmul_normal:
        ldx     EXP
        inx
        beq     fmul_clamp_j    ; exponent 256
        cpx     #$FF
        beq     fmul_clamp_j
        jmp     fpack
fmul_zero_j:
        jmp     fadd_zero
fmul_clamp_j:
        jmp     fadd_clamp

;;; FPA=FPA/B; B=0 clamps, then A=0 gives 0
;;; Restoring division of the 24-bit mantissas, one quotient bit a step,
;;; the remainder in FPA and the quotient in PR, high byte first.
ffp_fdiv:
        lda     3,X
        eor     FPA+3
        sta     SG              ; result sign
        lda     2,X
        asl     A
        lda     3,X
        rol     A               ; A=B's exponent
        beq     fmul_clamp_j    ; B=0
        sta     EB
        lda     FPA+2
        asl     A
        lda     FPA+3
        rol     A               ; A=A's exponent
        beq     fmul_zero_j     ; A=0
        sec
        sbc     EB
        bcc     fdiv_low
        adc     #127-1          ; C=1
        bcs     fmul_clamp_j
        bcc     fdiv_exp        ; always branch
fdiv_low:
        sbc     #129-1          ; C=0
        bcc     fmul_zero_j
fdiv_exp:
        sta     EXP             ; exponent difference+127
        lda     0,X
        sta     MB
        lda     1,X
        sta     MB+1
        lda     2,X
        ora     #$80
        sta     MB+2
        lda     FPA+2
        ora     #$80
        sta     FPA+2
        ldx     #2              ; the quotient's high byte first
        lda     #1
        sta     QB              ; its bits after a 1
        lda     FPA
        cmp     MB
        lda     FPA+1
        sbc     MB+1
        lda     FPA+2
        sbc     MB+2
        bcs     fdiv_try        ; B's mantissa<=A's
        lda     EXP
        beq     fmul_zero_j     ; exponent 0
        dec     EXP
fdiv_shift:
        asl     FPA
        rol     FPA+1
        rol     FPA+2
        bcs     fdiv_sub        ; the remainder's bit 24
fdiv_try:
        sec
        lda     FPA
        sbc     MB
        sta     TMP
        lda     FPA+1
        sbc     MB+1
        tay
        lda     FPA+2
        sbc     MB+2
        bcc     fdiv_bit        ; C=0: no quotient bit
        sta     FPA+2
        sty     FPA+1
        lda     TMP
        sta     FPA
fdiv_bit:
        rol     QB
        bcc     fdiv_shift
        lda     QB              ; 8 bits
        sta     PR,X
        lda     #1
        sta     QB
        dex
        bpl     fdiv_shift
        ldx     EXP
        beq     fdiv_zero       ; exponent 0
        cpx     #$FF
        beq     fdiv_clamp
        lda     PR
        sta     FPA
        lda     PR+1
        sta     FPA+1
        lda     PR+2
        jmp     fpack
fdiv_zero:
        jmp     fadd_zero
fdiv_clamp:
        jmp     fadd_clamp
fdiv_sub:                       ; C=1
        lda     FPA
        sbc     MB
        sta     FPA
        lda     FPA+1
        sbc     MB+1
        sta     FPA+1
        lda     FPA+2
        sbc     MB+2
        sta     FPA+2
        sec
        bcs     fdiv_bit        ; always branch

;;; Compare FPA with B: A, N and Z are those of -1, 0 or 1 for A<B, A=B
;;; or A>B, for BMI and BEQ. Any float of exponent 0 is zero. X and Y
;;; are kept.
ffp_fcmp:
        lda     FPA+3
        eor     3,X
        bmi     fcmp_signs
        lda     FPA+3
        cmp     3,X
        bne     fcmp_order
        asl     A
        bne     fcmp_rest
        lda     FPA+2
        ora     2,X
        bpl     fcmp_eq         ; both zero
fcmp_rest:
        lda     FPA+2
        cmp     2,X
        bne     fcmp_order
        lda     FPA+1
        cmp     1,X
        bne     fcmp_order
        lda     FPA
        cmp     0,X
        beq     fcmp_eq
fcmp_order:                     ; C=1 if A's magnitude is the larger
        ror     A
        eor     FPA+3
        bpl     fcmp_lt
fcmp_gt:
        lda     #1
        rts
fcmp_signs:
        lda     FPA+3
        ora     3,X
        asl     A
        bne     fcmp_sign
        lda     FPA+2
        ora     2,X
        bpl     fcmp_eq         ; both zero
fcmp_sign:
        lda     FPA+3
        bpl     fcmp_gt
fcmp_lt:
        lda     #$FF
        rts
fcmp_eq:
        lda     #0
        rts

;;; FPA=float(X:A)
ffp_flti:
        stx     SG
        sta     FPA+1
        ldy     #0
        sty     FPA
        txa
        bpl     flti_pos
        sec
        tya
        sbc     FPA+1
        sta     FPA+1
        tya
        sbc     SG
flti_pos:                       ; A:FPA+1 the magnitude
        ldx     #142            ; the exponent of A:FPA+1*2^-16
        cmp     #0
        bne     flti_bits
        lda     FPA+1
        beq     flti_zero
        sty     FPA+1
        ldx     #142-8
flti_bits:
        cmp     #$80
        bcs     flti_pack
flti_loop:
        dex
        asl     FPA+1
        rol     A
        bpl     flti_loop
flti_pack:
        jmp     fpack
flti_zero:
        sta     FPA+2
        sta     FPA+3
        rts

;;; FPA=-FPA as a long
fneg32:
        sec
        lda     #0
        sbc     FPA
        sta     FPA
        lda     #0
        sbc     FPA+1
        sta     FPA+1
        lda     #0
        sbc     FPA+2
        sta     FPA+2
        lda     #0
        sbc     FPA+3
        sta     FPA+3
        rts

;;; FPA=float(FPA as a long)
ffp_fltl:
        lda     FPA+3
        sta     SG
        bpl     fltl_pos
        jsr     fneg32
fltl_pos:
        ldx     #158            ; the exponent of FPA*2^-32
        ldy     #0
fltl_byte:
        lda     FPA+3
        bne     fltl_bits
        lda     FPA+2
        sta     FPA+3
        lda     FPA+1
        sta     FPA+2
        lda     FPA
        sta     FPA+1
        sty     FPA
        txa
        sec
        sbc     #8
        tax
        cpx     #158-32
        bne     fltl_byte
        rts                     ; +0
fltl_bits:
        bmi     fltl_pack
fltl_loop:
        dex
        asl     FPA
        rol     FPA+1
        rol     FPA+2
        rol     A
        bpl     fltl_loop
fltl_pack:
        ldy     FPA+1
        sty     FPA
        ldy     FPA+2
        sty     FPA+1
        jmp     fpack

;;; X:A=int(FPA), truncated toward zero, clamped
ffp_fixi:
        lda     FPA+2
        asl     A
        lda     FPA+3
        rol     A               ; A=exponent
        cmp     #127
        bcc     fixi_zero       ; |A|<1
        cmp     #142
        bcs     fixi_clamp
        eor     #$FF
        adc     #142+1          ; C=0
        tax                     ; 1 to 15 places right
        lda     FPA+1
        sta     PR
        lda     FPA+2
        ora     #$80            ; the high 16 bits of the mantissa
fixi_loop:
        lsr     A
        ror     PR
        dex
        bne     fixi_loop
        ldy     FPA+3
        bmi     fixi_neg
        tax
        lda     PR
        rts
fixi_neg:
        sta     PR+1
        sec
        txa                     ; X=0
        sbc     PR
        tay
        txa
        sbc     PR+1
        tax
        tya
        rts
fixi_zero:
        lda     #0
        tax
        rts
fixi_clamp:
        lda     #$FF
        ldx     #$7F
        ldy     FPA+3
        bpl     fixi_exit
        lda     #0
        ldx     #$80
fixi_exit:
        rts

;;; FPA=long(FPA), truncated toward zero, clamped
ffp_fixl:
        lda     FPA+2
        asl     A
        lda     FPA+3
        sta     SG
        rol     A               ; A=exponent
        cmp     #127
        bcc     fixl_zero       ; |A|<1
        cmp     #158
        bcs     fixl_clamp
        eor     #$FF
        adc     #158+1          ; C=0
        tax                     ; 1 to 31 places right
        lda     FPA+2
        ora     #$80
        sta     FPA+3
        lda     FPA+1
        sta     FPA+2
        lda     FPA
        sta     FPA+1
        ldy     #0
        sty     FPA             ; the mantissa*2^8
fixl_bytes:
        txa
        sec
        sbc     #8
        bcc     fixl_bits
        tax
        lda     FPA+1
        sta     FPA
        lda     FPA+2
        sta     FPA+1
        lda     FPA+3
        sta     FPA+2
        sty     FPA+3
        bcs     fixl_bytes      ; always branch
fixl_bits:
        txa
        beq     fixl_sign
fixl_loop:
        lsr     FPA+3
        ror     FPA+2
        ror     FPA+1
        ror     FPA
        dex
        bne     fixl_loop
fixl_sign:
        lda     SG
        bpl     fixl_exit
        jmp     fneg32
fixl_exit:
        rts
fixl_zero:
        jmp     fadd_zero
fixl_clamp:
        ldx     #$FF
        ldy     #$7F
        lda     SG
        bpl     fixl_clamped
        inx
        iny
fixl_clamped:
        stx     FPA
        stx     FPA+1
        stx     FPA+2
        sty     FPA+3
        rts
