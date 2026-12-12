;;; -*- mode: asm; mode: flyspell-prog; -*-

;;; FMUL's products for our own fast floating point (ffp.inc) with no
;;; MUL: x*y=q(x+y)-q(|x-y|), q(n)=n*n/4 from the tables in ffp_qsq.inc,
;;; and x*x=q(2*x).

;;; The products of a square, B's mantissa by itself: the cross
;;; products once, doubled
fmul_square:
        lda     fB1             ; b1*b1=q(2*b1)
        lsla
        tax
        bcs     fsqr_b1_h
        lda     QSL,x
        sta     fM0
        lda     QSH,x
        sta     fM1
        bra     fsqr_b1_d
fsqr_b1_h:
        lda     QSL+256,x
        sta     fM0
        lda     QSH+256,x
        sta     fM1
fsqr_b1_d:
        lda     fB2             ; b2*b2<<16=q(2*b2)<<16
        lsla
        tax
        bcs     fsqr_b2_h
        lda     QSL,x
        sta     fM2
        lda     QSH,x
        sta     fM3
        bra     fsqr_b2_d
fsqr_b2_h:
        lda     QSL+256,x
        sta     fM2
        lda     QSH+256,x
        sta     fM3
fsqr_b2_d:
        lda     fB2             ; b2*b1, doubled at <<8
        add     fB1
        tax
        bcs     fsqr_b2b1_h
        lda     QSL,x
        sta     fQL
        lda     QSH,x
        bra     fsqr_b2b1_d
fsqr_b2b1_h:
        lda     QSL+256,x
        sta     fQL
        lda     QSH+256,x
fsqr_b2b1_d:
        sta     fQH
        lda     fB2
        sub     fB1
        bcc     fsqr_b2b1_p
        nega
fsqr_b2b1_p:
        tax
        lda     fQL
        sub     QSL,x
        sta     fQL
        lda     fQH
        sbc     QSH,x
        sta     fQH
        lsl     fQL
        rol     fQH
        bcc     fsqr_b2b1_2_c
        inc     fM3
fsqr_b2b1_2_c:
        lda     fQL
        add     fM1
        sta     fM1
        lda     fQH
        adc     fM2
        sta     fM2
        bcc     fsqr_b2b1_c
        inc     fM3
fsqr_b2b1_c:
        lda     fB2             ; b2*b0, doubled
        add     fB0
        tax
        bcs     fsqr_b2b0_h
        lda     QSL,x
        sta     fQL
        lda     QSH,x
        bra     fsqr_b2b0_d
fsqr_b2b0_h:
        lda     QSL+256,x
        sta     fQL
        lda     QSH+256,x
fsqr_b2b0_d:
        sta     fQH
        lda     fB2
        sub     fB0
        bcc     fsqr_b2b0_p
        nega
fsqr_b2b0_p:
        tax
        lda     fQL
        sub     QSL,x
        sta     fQL
        lda     fQH
        sbc     QSH,x
        sta     fQH
        lsl     fQL
        rol     fQH
        bcc     fsqr_b2b0_2_c
        inc     fM2
        bne     fsqr_b2b0_2_c
        inc     fM3
fsqr_b2b0_2_c:
        lda     fQL
        add     fM0
        sta     fM0
        lda     fQH
        adc     fM1
        sta     fM1
        bcc     fsqr_b2b0_c
        inc     fM2
        bne     fsqr_b2b0_c
        inc     fM3
fsqr_b2b0_c:
        lda     fB1             ; b1*b0, its high byte doubled
        add     fB0
        tax
        bcs     fsqr_b1b0_h
        lda     QSL,x
        sta     fQL
        lda     QSH,x
        bra     fsqr_b1b0_d
fsqr_b1b0_h:
        lda     QSL+256,x
        sta     fQL
        lda     QSH+256,x
fsqr_b1b0_d:
        sta     fQH
        lda     fB1
        sub     fB0
        bcc     fsqr_b1b0_p
        nega
fsqr_b1b0_p:
        tax
        lda     fQL
        sub     QSL,x
        sta     fQL
        lda     fQH
        sbc     QSH,x
        lsla
        bcc     fsqr_b1b0_2_c
        inc     fM1
        bne     fsqr_b1b0_2_c
        inc     fM2
        bne     fsqr_b1b0_2_c
        inc     fM3
fsqr_b1b0_2_c:
        add     fM0
        sta     fM0
        bcc     fsqr_b1b0_c
        inc     fM1
        bne     fsqr_b1b0_c
        inc     fM2
        bne     fsqr_b1b0_c
        inc     fM3
fsqr_b1b0_c:
        jmp     fmul_normalize

;;; The products of A's mantissa and B's
fmul_general:
        lda     fA1             ; a1*b1
        add     fB1
        tax
        bcs     fmul_a1b1_h
        lda     QSL,x
        sta     fQL
        lda     QSH,x
        bra     fmul_a1b1_d
fmul_a1b1_h:
        lda     QSL+256,x
        sta     fQL
        lda     QSH+256,x
fmul_a1b1_d:
        sta     fQH
        lda     fA1
        sub     fB1
        bcc     fmul_a1b1_p
        nega
fmul_a1b1_p:
        tax
        lda     fQL
        sub     QSL,x
        sta     fM0
        lda     fQH
        sbc     QSH,x
        sta     fM1
        lda     fA2             ; a2*b2<<16
        add     fB2
        tax
        bcs     fmul_a2b2_h
        lda     QSL,x
        sta     fQL
        lda     QSH,x
        bra     fmul_a2b2_d
fmul_a2b2_h:
        lda     QSL+256,x
        sta     fQL
        lda     QSH+256,x
fmul_a2b2_d:
        sta     fQH
        lda     fA2
        sub     fB2
        bcc     fmul_a2b2_p
        nega
fmul_a2b2_p:
        tax
        lda     fQL
        sub     QSL,x
        sta     fM2
        lda     fQH
        sbc     QSH,x
        sta     fM3
        lda     fA2             ; a2*b1, added at <<8
        add     fB1
        tax
        bcs     fmul_a2b1_h
        lda     QSL,x
        sta     fQL
        lda     QSH,x
        bra     fmul_a2b1_d
fmul_a2b1_h:
        lda     QSL+256,x
        sta     fQL
        lda     QSH+256,x
fmul_a2b1_d:
        sta     fQH
        lda     fA2
        sub     fB1
        bcc     fmul_a2b1_p
        nega
fmul_a2b1_p:
        tax
        lda     fQL
        sub     QSL,x
        sta     fQL
        lda     fQH
        sbc     QSH,x
        sta     fQH
        lda     fQL
        add     fM1
        sta     fM1
        lda     fQH
        adc     fM2
        sta     fM2
        bcc     fmul_a2b1_c
        inc     fM3
fmul_a2b1_c:
        lda     fA1             ; a1*b2, added at <<8
        add     fB2
        tax
        bcs     fmul_a1b2_h
        lda     QSL,x
        sta     fQL
        lda     QSH,x
        bra     fmul_a1b2_d
fmul_a1b2_h:
        lda     QSL+256,x
        sta     fQL
        lda     QSH+256,x
fmul_a1b2_d:
        sta     fQH
        lda     fA1
        sub     fB2
        bcc     fmul_a1b2_p
        nega
fmul_a1b2_p:
        tax
        lda     fQL
        sub     QSL,x
        sta     fQL
        lda     fQH
        sbc     QSH,x
        sta     fQH
        lda     fQL
        add     fM1
        sta     fM1
        lda     fQH
        adc     fM2
        sta     fM2
        bcc     fmul_a1b2_c
        inc     fM3
fmul_a1b2_c:
        lda     fA2             ; a2*b0, added
        add     fB0
        tax
        bcs     fmul_a2b0_h
        lda     QSL,x
        sta     fQL
        lda     QSH,x
        bra     fmul_a2b0_d
fmul_a2b0_h:
        lda     QSL+256,x
        sta     fQL
        lda     QSH+256,x
fmul_a2b0_d:
        sta     fQH
        lda     fA2
        sub     fB0
        bcc     fmul_a2b0_p
        nega
fmul_a2b0_p:
        tax
        lda     fQL
        sub     QSL,x
        sta     fQL
        lda     fQH
        sbc     QSH,x
        sta     fQH
        lda     fQL
        add     fM0
        sta     fM0
        lda     fQH
        adc     fM1
        sta     fM1
        bcc     fmul_a2b0_c
        inc     fM2
        bne     fmul_a2b0_c
        inc     fM3
fmul_a2b0_c:
        lda     fA0             ; a0*b2, added
        add     fB2
        tax
        bcs     fmul_a0b2_h
        lda     QSL,x
        sta     fQL
        lda     QSH,x
        bra     fmul_a0b2_d
fmul_a0b2_h:
        lda     QSL+256,x
        sta     fQL
        lda     QSH+256,x
fmul_a0b2_d:
        sta     fQH
        lda     fA0
        sub     fB2
        bcc     fmul_a0b2_p
        nega
fmul_a0b2_p:
        tax
        lda     fQL
        sub     QSL,x
        sta     fQL
        lda     fQH
        sbc     QSH,x
        sta     fQH
        lda     fQL
        add     fM0
        sta     fM0
        lda     fQH
        adc     fM1
        sta     fM1
        bcc     fmul_a0b2_c
        inc     fM2
        bne     fmul_a0b2_c
        inc     fM3
fmul_a0b2_c:
        lda     fA1             ; a1*b0, its high byte added
        add     fB0
        tax
        bcs     fmul_a1b0_h
        lda     QSL,x
        sta     fQL
        lda     QSH,x
        bra     fmul_a1b0_d
fmul_a1b0_h:
        lda     QSL+256,x
        sta     fQL
        lda     QSH+256,x
fmul_a1b0_d:
        sta     fQH
        lda     fA1
        sub     fB0
        bcc     fmul_a1b0_p
        nega
fmul_a1b0_p:
        tax
        lda     fQL
        sub     QSL,x
        sta     fQL
        lda     fQH
        sbc     QSH,x
        add     fM0
        sta     fM0
        bcc     fmul_a1b0_c
        inc     fM1
        bne     fmul_a1b0_c
        inc     fM2
        bne     fmul_a1b0_c
        inc     fM3
fmul_a1b0_c:
        lda     fA0             ; a0*b1, its high byte added
        add     fB1
        tax
        bcs     fmul_a0b1_h
        lda     QSL,x
        sta     fQL
        lda     QSH,x
        bra     fmul_a0b1_d
fmul_a0b1_h:
        lda     QSL+256,x
        sta     fQL
        lda     QSH+256,x
fmul_a0b1_d:
        sta     fQH
        lda     fA0
        sub     fB1
        bcc     fmul_a0b1_p
        nega
fmul_a0b1_p:
        tax
        lda     fQL
        sub     QSL,x
        sta     fQL
        lda     fQH
        sbc     QSH,x
        add     fM0
        sta     fM0
        bcc     fmul_a0b1_c
        inc     fM1
        bne     fmul_a0b1_c
        inc     fM2
        bne     fmul_a0b1_c
        inc     fM3
fmul_a0b1_c:
        jmp     fmul_normalize
