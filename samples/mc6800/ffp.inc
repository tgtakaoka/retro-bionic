;;; -*- mode: asm; mode: flyspell-prog; -*-

;;; Our own fast floating point, in the spirit of MC68343 FFP: single
;;; precision in the IEEE layout, but no rounding (mantissas truncate),
;;; no NaN, infinity or denormals (a biased exponent of 0 is zero) and
;;; no flags. A zero result is +0, overflow clamps to the largest float
;;; of the sign (7F7FFFFF), so no result has exponent FF and no operand
;;; should, and underflow gives +0. FMUL drops the low by low partial
;;; product.
;;;
;;; ../mc6801/ffp.inc in MC6800 code, which has no D register and no
;;; MUL: products come from a table of quarter squares (qsquare.inc).
;;; A and the result are FPA, a float in the direct page, and B is the
;;; float X points to, which may be FPA itself. Each entry may change
;;; A, B and X and the working storage from FFPW to $7F, which makes it
;;; not reentrant; FCMP keeps A, B and X. FPA and FFPW are in
;;; ffp_entry.inc.

;;; Working storage
FB:     equ     FFPW            ; B, 4 bytes
MB:     equ     FFPW+4          ; the smaller mantissa aligned, 4 bytes
QP:     equ     MB              ; umul8's partial, 2 bytes
QA:     equ     MB+2            ; umul8's operands
QB:     equ     MB+3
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
CNT:    equ     FFPW+24         ; a count
QX:     equ     FFPW+25         ; a quarter square's address, 2 bytes

;;; A:B=A*B, unsigned, from quarter squares
;;; @clobber X
umul8:
        staa    QA
        stab    QB
        sba                     ; A=a-b
        bcc     umul8_diff
        nega                    ; |a-b|
umul8_diff:
        clrb
        asla
        rolb
        addb    #QSQ>>8
        stab    QX
        staa    QX+1
        ldx     QX
        ldaa    0,x
        ldab    1,x
        staa    QP
        stab    QP+1            ; QSQ[|a-b|]
        ldaa    QA
        adda    QB              ; C=bit 8 of a+b
        ldab    #0
        rolb
        asla
        rolb
        addb    #QSQ>>8
        stab    QX
        staa    QX+1
        ldx     QX
        ldab    1,x
        subb    QP+1
        ldaa    0,x
        sbca    QP              ; QSQ[a+b]-QSQ[|a-b|]
        rts

;;; A:B=A*A, unsigned, the quarter square of 2*A
;;; @clobber X
usqr8:
        clrb
        asla
        rolb
        asla
        rolb
        addb    #QSQ>>8
        stab    QX
        staa    QX+1
        ldx     QX
        ldaa    0,x
        ldab    1,x
        rts

;;; Swap FPA and FB
fadd_swap:
        ldx     FPA
        stx     TMP
        ldx     FB
        stx     FPA
        ldx     TMP
        stx     FB
        ldx     FPA+2
        stx     TMP
        ldx     FB+2
        stx     FPA+2
        ldx     TMP
        stx     FB+2
        rts

;;; FPA=FPA-B
ffp_fsub:
        ldaa    0,x
        eora    #$80            ; -B
        bra     fadd_b
;;; FPA=FPA+B
;;; Mantissas add as 32 bits, the low byte a guard for what the smaller
;;; operand loses to its alignment. FPA becomes the larger operand, FB
;;; the smaller.
ffp_fadd:
        ldaa    0,x
fadd_b:
        staa    FB
        ldaa    1,x
        staa    FB+1
        ldx     2,x
        stx     FB+2            ; B, read before FPA is written
        ldab    FB+1
        aslb
        ldaa    FB
        rola                    ; A=B's exponent
        beq     fadd_b_zero
        staa    EXP
        ldab    FPA+1
        aslb
        ldaa    FPA
        rola                    ; A=A's exponent
        beq     fadd_a_zero
        suba    EXP             ; A=exponent difference
        bcc     fadd_ordered
        nega
        staa    CNT
        bsr     fadd_swap       ; B is larger
        ldaa    CNT
fadd_ordered:
        cmpa    #25
        bhs     fadd_rts        ; the smaller is lost
        ldab    FPA
        eorb    FB
        bpl     fadd_signed
        tsta
        bne     fadd_signed
        ldab    FPA+1           ; the same exponents and a subtraction:
        cmpb    FB+1            ; the larger mantissa to FPA
        bne     fadd_compared
        ldab    FPA+2
        cmpb    FB+2
        bne     fadd_compared
        ldab    FPA+3
        cmpb    FB+3
fadd_compared:
        bhs     fadd_signed
        bsr     fadd_swap
        clra
fadd_signed:
        ldab    FPA
        andb    #$80
        stab    SG              ; result sign
        ldab    FPA+1
        aslb
        ldab    FPA
        rolb
        stab    EXP             ; result exponent
        staa    CNT
        ldab    FB+3            ; m0:0 in MB+2
        stab    MB+2
        clr     MB+3
        ldaa    FB+1
        oraa    #$80
        ldab    FB+2            ; m2:m1 in A:B
        bra     fadd_bytes
fadd_b_zero:                    ; B is zero: A, or +0 for a zero A
        ldab    FPA+1
        aslb
        ldaa    FPA
        rola
        bne     fadd_rts
fadd_zero:
        clra
        staa    FPA
        staa    FPA+1
        staa    FPA+2
        staa    FPA+3
fadd_rts:
        rts
fadd_a_zero:                    ; A is zero: B
        ldx     FB
        stx     FPA
        ldx     FB+2
        stx     FPA+2
        rts
fadd_byte:                      ; a byte right
        pshb
        ldab    MB+2
        stab    MB+3
        pulb
        stab    MB+2
        tab
        clra
        psha
        ldaa    CNT
        suba    #8
        staa    CNT
        pula
fadd_bytes:
        psha
        ldaa    CNT
        cmpa    #8
        pula
        bhs     fadd_byte
        tst     CNT
        beq     fadd_aligned
fadd_bits:
        lsra
        rorb
        ror     MB+2
        ror     MB+3
        dec     CNT
        bne     fadd_bits
fadd_aligned:
        staa    MB
        stab    MB+1
        ldab    FPA
        eorb    FB
        bmi     fadd_sub
        ldab    FPA+3
        addb    MB+2
        stab    FPA+3
        ldab    FPA+2
        adcb    MB+1
        ldaa    FPA+1
        oraa    #$80
        adca    MB
        bcc     fadd_pack
        rora                    ; carry out: one place right
        rorb
        ror     FPA+3
        inc     EXP
        psha
        ldaa    EXP
        cmpa    #$FF
        pula
        beq     fadd_clamp      ; exponent FF
;;; A:B:FPA+3 the mantissa, its top bit set
fadd_pack:
        stab    FPA+2
        tab
        aslb                    ; the hidden bit out
        ldaa    EXP
        lsra
        rorb                    ; exponent bit 0
        oraa    SG
        staa    FPA
        stab    FPA+1
        rts
fadd_clamp:
        ldaa    SG
        oraa    #$7F
        staa    FPA
        ldaa    #$7F
        staa    FPA+1
        ldx     #$FFFF
        stx     FPA+2
        rts

fadd_sub:
        clra
        suba    MB+3
        staa    GD
        ldaa    FPA+3
        sbca    MB+2
        staa    FPA+3
        ldab    FPA+2
        sbcb    MB+1
        ldaa    FPA+1
        oraa    #$80
        sbca    MB
        bmi     fadd_pack       ; normalized
        clr     CNT             ; places left
        tsta
        bne     fadd_norm_bits
        tstb
        bne     fadd_norm_byte
        ldaa    FPA+3
        oraa    GD
        beq     fadd_sub_zero   ; A=B
        clra
fadd_norm_byte:                 ; a byte left
        tba
        ldab    FPA+3
        psha
        ldaa    GD
        staa    FPA+3
        pula
        clr     GD
        psha
        ldaa    CNT
        adda    #8
        staa    CNT
        pula
        tsta
        beq     fadd_norm_byte
        bmi     fadd_norm_done
fadd_norm_bits:
        inc     CNT
        asl     GD
        rol     FPA+3
        rolb
        rola
        bpl     fadd_norm_bits
fadd_norm_done:
        psha
        ldaa    EXP
        suba    CNT
        bls     fadd_underflow  ; exponent<=0
        staa    EXP
        pula
        bra     fadd_pack
fadd_underflow:
        pula
fadd_sub_zero:
        jmp     fadd_zero

;;; FMUL's exits, before it to be in reach
fmul_sq_clamp:
        ldx     #$7F7F
        stx     FPA
        ldx     #$FFFF
        stx     FPA+2
        rts
fmul_zero:
        ldx     #0
        stx     FPA
        stx     FPA+2
        rts

;;; FPA=FPA*B
;;; With A's mantissa bytes a2:a1:a0 and B's b2:b1:b0, the product is
;;; a2:a1*b2:b1 + (a2:a1*b0 + a0*b2:b1)/2^8, each of the two last
;;; truncated, eight products, or five for a square.
ffp_fmul:
        ldaa    0,x
        cmpa    FPA
        bne     fmul_general_j
        ldaa    1,x
        cmpa    FPA+1
        bne     fmul_general_j
        ldaa    2,x
        cmpa    FPA+2
        bne     fmul_general_j
        ldaa    3,x
        cmpa    FPA+3
        beq     fmul_square
fmul_general_j:
        jmp     fmul_general
;;; A*A: a2:a1*a2:a1 + 2*(a2:a1*a0)/2^8, its exponent 2*e-126 for a
;;; product from 2^31 or 2*e-127 below; e from 64 to 190 keeps both
;;; from 1 to 254.
fmul_square:
        ldab    FPA+1
        aslb
        ldaa    FPA
        rola                    ; A=exponent
        cmpa    #64
        blo     fmul_zero       ; underflow
        cmpa    #190
        bhi     fmul_sq_clamp   ; overflow
        staa    EA
        lsrb
        orab    #$80
        stab    A2
        tba
        jsr     usqr8          ; a2*a2
        staa    PR
        stab    PR+1
        ldaa    FPA+2
        ldab    FPA+3
        jsr     umul8          ; a1*a0
        staa    PR+3
        clr     PR+2
        ldaa    A2
        ldab    FPA+3
        jsr     umul8          ; a2*a0
        addb    PR+3
        adca    PR+2
        aslb
        rola
        stab    PR+3
        staa    PR+2
        bcc     fmul_sq_a1
        inc     PR+1
        bne     fmul_sq_a1
        inc     PR
fmul_sq_a1:
        ldaa    FPA+2
        jsr     usqr8          ; a1*a1
        addb    PR+3
        stab    PR+3
        adca    PR+2
        staa    PR+2
        bcc     fmul_sq_mid
        inc     PR+1
        bne     fmul_sq_mid
        inc     PR
fmul_sq_mid:
        ldaa    A2
        ldab    FPA+2
        jsr     umul8          ; a2*a1
        aslb
        rola
        bcc     fmul_sq_mid2
        inc     PR
fmul_sq_mid2:
        addb    PR+2
        stab    PR+2
        adca    PR+1
        staa    PR+1
        bcc     fmul_sq_pack
        inc     PR
fmul_sq_pack:
        ldab    PR+1
        ldaa    PR
        bmi     fmul_sq_normal_j
        asl     PR+3            ; 2*e-127: exponent bit 0 set
        rol     PR+2
        rolb
        rola
        stab    FPA+2
        ldab    PR+2
        stab    FPA+3
        staa    FPA+1
        ldaa    EA
        suba    #64
        staa    FPA
        rts
fmul_sq_normal_j:
        bra     fmul_sq_normal
fmul_sq_normal:                 ; 2*e-126: exponent bit 0 clear
        stab    FPA+2
        ldab    PR+2
        stab    FPA+3
        anda    #$7F
        staa    FPA+1
        ldaa    EA
        suba    #63
        staa    FPA
        rts

;;; A*B
fmul_gzero:
        jmp     fmul_zero
fmul_general:
        ldab    1,x
        aslb
        ldaa    0,x
        rola                    ; A=B's exponent
        beq     fmul_gzero
        staa    EW+1
        lsrb
        orab    #$80
        stab    B2
        ldaa    2,x
        staa    B1
        ldaa    3,x
        staa    B1+1
        ldaa    0,x
        eora    FPA
        anda    #$80
        staa    SG              ; result sign
        ldab    FPA+1
        aslb
        ldaa    FPA
        rola                    ; A=A's exponent
        beq     fmul_gzero
        lsrb
        orab    #$80
        stab    A2
        tab
        clra
        addb    EW+1
        adca    #0
        subb    #127
        sbca    #0
        staa    EW
        stab    EW+1            ; result exponent if the product is below 2^31
        ldaa    A2
        ldab    B2
        jsr     umul8          ; a2*b2
        staa    PR
        stab    PR+1
        ldaa    FPA+2
        ldab    B1
        jsr     umul8          ; a1*b1
        staa    PR+2
        stab    PR+3
        ldaa    A2
        ldab    B1
        jsr     umul8          ; a2*b1
        addb    PR+2
        stab    PR+2
        adca    PR+1
        staa    PR+1
        bcc     fmul_mid
        inc     PR
fmul_mid:
        ldaa    FPA+2
        ldab    B2
        jsr     umul8          ; a1*b2
        addb    PR+2
        stab    PR+2
        adca    PR+1
        staa    PR+1
        bcc     fmul_low
        inc     PR
fmul_low:
        ldaa    FPA+2
        ldab    B1+1
        jsr     umul8          ; a1*b0
        staa    TMP+1
        ldaa    FPA+3
        ldab    B1
        jsr     umul8          ; a0*b1
        adda    TMP+1
        staa    TMP+1
        ldaa    #0
        rola
        staa    TMP             ; the two high bytes
        ldaa    A2
        ldab    B1+1
        jsr     umul8          ; a2*b0
        addb    TMP+1
        stab    TMP+1
        adca    TMP
        staa    TMP
        ldaa    FPA+3
        ldab    B2
        jsr     umul8          ; a0*b2
        addb    TMP+1
        adca    TMP
        bcc     fmul_low16
        inc     PR+1
        bne     fmul_low16
        inc     PR
fmul_low16:
        addb    PR+3
        stab    PR+3
        adca    PR+2
        staa    PR+2
        bcc     fmul_product
        inc     PR+1
        bne     fmul_product
        inc     PR
fmul_product:
        ldaa    PR
        bmi     fmul_normal
        asl     PR+3
        rol     PR+2
        rol     PR+1
        rol     PR
        bra     fmul_range
fmul_normal:
        inc     EW+1
        bne     fmul_range
        inc     EW
fmul_range:
        ldaa    EW
        bmi     fmul_underflow  ; exponent<0
        bne     fmul_overflow   ; exponent>255
        ldaa    EW+1
        beq     fmul_underflow  ; exponent 0
        cmpa    #$FF
        beq     fmul_overflow
        ldx     PR+1
        stx     FPA+2
        ldab    PR
        aslb                    ; the hidden bit out
        lsra
        rorb                    ; exponent bit 0
        oraa    SG
        staa    FPA
        stab    FPA+1
        rts
fmul_underflow:
        jmp     fmul_zero
fmul_overflow:
        ldaa    SG
        oraa    #$7F
        staa    FPA
        ldaa    #$7F
        staa    FPA+1
        ldx     #$FFFF
        stx     FPA+2
        rts

;;; FDIV's exits, before it to be in reach
fdiv_zero:
        ldx     #0
        stx     FPA
        stx     FPA+2
        rts
fdiv_clamp:
        ldaa    SG
        oraa    #$7F
        staa    FPA
        ldaa    #$7F
        staa    FPA+1
        ldx     #$FFFF
        stx     FPA+2
        rts

;;; FPA=FPA/B; B=0 clamps, then A=0 gives 0
;;; Restoring division of the 24-bit mantissas, one quotient bit a step,
;;; the quotient in MB.
ffp_fdiv:
        ldaa    0,x
        eora    FPA
        anda    #$80
        staa    SG              ; result sign
        ldab    1,x
        aslb
        ldaa    0,x
        rola                    ; A=B's exponent
        beq     fdiv_clamp      ; B=0
        staa    EA
        lsrb
        orab    #$80
        stab    B2
        ldaa    2,x
        staa    B1
        ldaa    3,x
        staa    B1+1            ; B's mantissa
        ldab    FPA+1
        aslb
        ldaa    FPA
        rola                    ; A=A's exponent
        beq     fdiv_zero       ; A=0
        tab
        clra
        subb    EA
        sbca    #0
        addb    #127
        adca    #0
        staa    EW
        stab    EW+1            ; exponent difference+127
        clr     PR
        ldab    FPA+1
        orab    #$80
        stab    PR+1
        ldx     FPA+2
        stx     PR+2            ; A's mantissa
        cmpb    B2
        bne     fdiv_order
        ldaa    PR+2
        cmpa    B1
        bne     fdiv_order
        ldaa    PR+3
        cmpa    B1+1
fdiv_order:
        bhs     fdiv_start      ; B's mantissa<=A's
        asl     PR+3
        rol     PR+2
        rol     PR+1
        rol     PR
        ldab    EW+1
        subb    #1
        stab    EW+1
        ldaa    EW
        sbca    #0
        staa    EW
fdiv_start:
        ldaa    #24
        staa    CNT
fdiv_loop:
        ldab    PR+3
        subb    B1+1
        stab    TMP+1
        ldab    PR+2
        sbcb    B1
        stab    TMP
        ldab    PR+1
        sbcb    B2
        ldaa    PR
        sbca    #0
        bcs     fdiv_shift      ; C=1: no quotient bit
        staa    PR
        stab    PR+1
        ldx     TMP
        stx     PR+2
fdiv_shift:                     ; quotient bit=NOT C
        rol     MB+2
        rol     MB+1
        rol     MB
        asl     PR+3
        rol     PR+2
        rol     PR+1
        rol     PR
        dec     CNT
        bne     fdiv_loop
        com     MB
        com     MB+1
        com     MB+2
        ldaa    EW
        bmi     fdiv_underflow  ; exponent<0
        bne     fdiv_overflow   ; exponent>255
        ldaa    EW+1
        beq     fdiv_underflow  ; exponent 0
        cmpa    #$FF
        beq     fdiv_overflow
        ldx     MB+1
        stx     FPA+2
        ldab    MB
        aslb                    ; the hidden bit out
        lsra
        rorb                    ; exponent bit 0
        oraa    SG
        staa    FPA
        stab    FPA+1
        rts
fdiv_underflow:
        jmp     fdiv_zero
fdiv_overflow:
        jmp     fdiv_clamp

;;; Compare FPA with B, the flags set as by TSTA of -1, 0 or 1 for A<B,
;;; A=B or A>B, so that the signed branches work: any float of exponent
;;; 0 is zero. A, B and X are kept.
ffp_fcmp:
        psha
        pshb
        ldaa    0,x
        ldab    1,x
        bsr     fcmp_key
        staa    TMP
        stab    TMP+1           ; B's high word as a signed key
        ldaa    FPA
        ldab    FPA+1
        bsr     fcmp_key        ; A's
        subb    TMP+1
        sbca    TMP
        blt     fcmp_lt
        bne     fcmp_gt
        tstb
        bne     fcmp_gt
        ldaa    TMP             ; equal keys
        bne     fcmp_low
        ldab    TMP+1
        beq     fcmp_eq         ; both zero
fcmp_low:
        tst     TMP
        bmi     fcmp_neg
        ldab    FPA+3           ; unsigned low words
        subb    3,x
        ldaa    FPA+2
        sbca    2,x
        bcs     fcmp_lt
        bra     fcmp_ne
fcmp_neg:
        ldab    3,x             ; and reversed
        subb    FPA+3
        ldaa    2,x
        sbca    FPA+2
        bcs     fcmp_lt
fcmp_ne:
        bne     fcmp_gt
        tstb
        bne     fcmp_gt
fcmp_eq:
        clra
        bra     fcmp_exit
fcmp_lt:
        ldaa    #-1
        bra     fcmp_exit
fcmp_gt:
        ldaa    #1
fcmp_exit:
        tsta
        pulb
        pula
        rts
fcmp_key:
        bita    #$7F
        bne     fcmp_key_nz
        bitb    #$80
        bne     fcmp_key_nz
        clra
        clrb
        rts
fcmp_key_nz:
        tsta
        bpl     fcmp_key_exit
        eora    #$7F
        eorb    #$FF
fcmp_key_exit:
        rts

;;; FPA=float(A:B)
ffp_flti:
        clr     SG
        tsta
        bne     flti_nonzero
        tstb
        beq     flti_zero
flti_nonzero:
        tsta
        bpl     flti_pos
        coma
        comb
        addb    #1
        adca    #0
        psha
        ldaa    #$80
        staa    SG
        pula
flti_pos:
        psha
        ldaa    #142            ; the exponent of A:B*2^-16
        staa    EXP
        pula
        tsta
        bne     flti_bits
        tba
        clrb
        psha
        ldaa    EXP
        suba    #8
        staa    EXP
        pula
flti_bits:
        tsta
        bmi     flti_pack
flti_loop:
        dec     EXP
        aslb
        rola
        bpl     flti_loop
flti_pack:
        stab    FPA+2
        clr     FPA+3
        tab
        aslb                    ; the hidden bit out
        ldaa    EXP
        lsra
        rorb                    ; exponent bit 0
        oraa    SG
        staa    FPA
        stab    FPA+1
        rts
flti_zero:
        ldx     #0
        stx     FPA
        stx     FPA+2
        rts

;;; FPA=float(A:B:X)
ffp_fltl:
        staa    PR
        stab    PR+1
        stx     PR+2
        clr     SG
        tsta
        bpl     fltl_pos
        ldaa    #$80
        staa    SG
        clra
        suba    PR+3
        staa    PR+3
        ldaa    #0
        sbca    PR+2
        staa    PR+2
        ldaa    #0
        sbca    PR+1
        staa    PR+1
        ldaa    #0
        sbca    PR
        staa    PR
fltl_pos:
        ldaa    #158            ; the exponent of A:B:X*2^-32
        staa    EXP
fltl_byte:
        ldaa    PR
        bne     fltl_bits
        ldaa    PR+1
        oraa    PR+2
        oraa    PR+3
        beq     flti_zero       ; +0
        ldx     PR+1
        stx     PR
        ldaa    PR+3
        staa    PR+2
        clr     PR+3
        ldaa    EXP
        suba    #8
        staa    EXP
        bra     fltl_byte
fltl_bits:
        bmi     fltl_pack
fltl_loop:
        dec     EXP
        asl     PR+3
        rol     PR+2
        rol     PR+1
        rol     PR
        bpl     fltl_loop
fltl_pack:
        ldx     PR+1
        stx     FPA+2
        ldab    PR
        aslb                    ; the hidden bit out
        ldaa    EXP
        lsra
        rorb                    ; exponent bit 0
        oraa    SG
        staa    FPA
        stab    FPA+1
        rts

;;; A:B=int(FPA), truncated toward zero, clamped
ffp_fixi:
        ldab    FPA+1
        aslb
        ldaa    FPA
        rola                    ; A=exponent
        cmpa    #127
        blo     fixi_zero       ; |A|<1
        cmpa    #142
        bhs     fixi_clamp
        nega
        adda    #142
        staa    CNT             ; 1 to 15 places right
        ldaa    FPA+1
        oraa    #$80
        ldab    FPA+2           ; the high 16 bits of the mantissa
fixi_loop:
        lsra
        rorb
        dec     CNT
        bne     fixi_loop
        tst     FPA
        bpl     fixi_exit
        coma
        comb
        addb    #1
        adca    #0
fixi_exit:
        rts
fixi_zero:
        clra
        clrb
        rts
fixi_clamp:
        ldab    #$FF
        ldaa    #$7F
        tst     FPA
        bpl     fixi_exit
        clrb
        ldaa    #$80
        rts

;;; A:B:X=int(FPA), truncated toward zero, clamped
ffp_fixl:
        ldab    FPA+1
        aslb
        ldaa    FPA
        rola                    ; A=exponent
        cmpa    #127
        blo     fixl_zero       ; |A|<1
        cmpa    #158
        bhs     fixl_clamp
        nega
        adda    #158
        staa    CNT             ; 1 to 31 places right
        ldaa    FPA+1
        oraa    #$80
        staa    PR
        ldx     FPA+2
        stx     PR+1
        clr     PR+3            ; the mantissa*2^8
fixl_bytes:
        ldaa    CNT
        cmpa    #8
        blo     fixl_bits
        suba    #8
        staa    CNT
        ldaa    PR+2
        staa    PR+3
        ldaa    PR+1
        staa    PR+2
        ldaa    PR
        staa    PR+1
        clr     PR
        bra     fixl_bytes
fixl_bits:
        tsta
        beq     fixl_sign
fixl_loop:
        lsr     PR
        ror     PR+1
        ror     PR+2
        ror     PR+3
        dec     CNT
        bne     fixl_loop
fixl_sign:
        tst     FPA
        bpl     fixl_exit
        clra
        suba    PR+3
        staa    PR+3
        ldaa    #0
        sbca    PR+2
        staa    PR+2
        ldaa    #0
        sbca    PR+1
        staa    PR+1
        ldaa    #0
        sbca    PR
        staa    PR
fixl_exit:
        ldaa    PR
        ldab    PR+1
        ldx     PR+2
        rts
fixl_zero:
        clra
        clrb
        ldx     #0
        rts
fixl_clamp:
        ldab    #$FF
        ldaa    #$7F
        ldx     #$FFFF
        tst     FPA
        bpl     fixl_clamp_exit
        clrb
        ldaa    #$80
        ldx     #0
fixl_clamp_exit:
        rts
