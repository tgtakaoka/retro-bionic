;;; -*- mode: asm; mode: flyspell-prog; -*-

;;; FMUL's products for our own fast floating point (../mc6805/ffp.inc),
;;; by MUL.

;;; The products of a square, B's mantissa by itself: the cross
;;; products once, doubled
fmul_square:
        lda     fB1
        tax
        mul
        sta     fM0
        stx     fM1             ; b1*b1
        lda     fB2
        tax
        mul
        sta     fM2
        stx     fM3             ; b2*b2<<16
        lda     fB2
        ldx     fB1
        mul
        lsla
        rolx
        bcc     fsqr_b2b1
        inc     fM3
fsqr_b2b1:
        add     fM1
        sta     fM1
        txa
        adc     fM2
        sta     fM2
        bcc     fsqr_b2b0
        inc     fM3             ; +2*b2*b1<<8
fsqr_b2b0:
        lda     fB2
        ldx     fB0
        mul
        lsla
        rolx
        bcc     fsqr_b2b0_add
        inc     fM2
        bne     fsqr_b2b0_add
        inc     fM3
fsqr_b2b0_add:
        add     fM0
        sta     fM0
        txa
        adc     fM1
        sta     fM1
        bcc     fsqr_b1b0
        inc     fM2
        bne     fsqr_b1b0
        inc     fM3             ; +2*b2*b0
fsqr_b1b0:
        lda     fB1
        ldx     fB0
        mul
        txa
        lsla
        bcc     fsqr_b1b0_add
        inc     fM1
        bne     fsqr_b1b0_add
        inc     fM2
        bne     fsqr_b1b0_add
        inc     fM3
fsqr_b1b0_add:
        add     fM0
        sta     fM0
        bcc     fsqr_normalize
        inc     fM1
        bne     fsqr_normalize
        inc     fM2
        bne     fsqr_normalize
        inc     fM3             ; +2*(b1*b0>>8)
fsqr_normalize:
        jmp     fmul_normalize

;;; The products of A's mantissa and B's
fmul_general:
        lda     3,x
        sta     fA0
        lda     2,x
        sta     fA1
        lda     1,x
        ora     #$80
        sta     fA2             ; A's mantissa
        lda     fA1
        ldx     fB1
        mul
        sta     fM0
        stx     fM1             ; a1*b1
        lda     fA2
        ldx     fB2
        mul
        sta     fM2
        stx     fM3             ; a2*b2<<16
        lda     fA2
        ldx     fB1
        mul
        add     fM1
        sta     fM1
        txa
        adc     fM2
        sta     fM2
        bcc     fmul_a1b2
        inc     fM3             ; +a2*b1<<8
fmul_a1b2:
        lda     fA1
        ldx     fB2
        mul
        add     fM1
        sta     fM1
        txa
        adc     fM2
        sta     fM2
        bcc     fmul_a2b0
        inc     fM3             ; +a1*b2<<8
fmul_a2b0:
        lda     fA2
        ldx     fB0
        mul
        add     fM0
        sta     fM0
        txa
        adc     fM1
        sta     fM1
        bcc     fmul_a0b2
        inc     fM2
        bne     fmul_a0b2
        inc     fM3             ; +a2*b0
fmul_a0b2:
        lda     fA0
        ldx     fB2
        mul
        add     fM0
        sta     fM0
        txa
        adc     fM1
        sta     fM1
        bcc     fmul_a1b0
        inc     fM2
        bne     fmul_a1b0
        inc     fM3             ; +a0*b2
fmul_a1b0:
        lda     fA1
        ldx     fB0
        mul
        txa
        add     fM0
        sta     fM0
        bcc     fmul_a0b1
        inc     fM1
        bne     fmul_a0b1
        inc     fM2
        bne     fmul_a0b1
        inc     fM3             ; +a1*b0>>8
fmul_a0b1:
        lda     fA0
        ldx     fB1
        mul
        txa
        add     fM0
        sta     fM0
        bcc     fgen_normalize
        inc     fM1
        bne     fgen_normalize
        inc     fM2
        bne     fgen_normalize
        inc     fM3             ; +a0*b1>>8
fgen_normalize:
        jmp     fmul_normalize
