;;; -*- mode: asm; mode: flyspell-prog; -*-

;;; Our own fast floating point, in the spirit of MC68343 FFP: single
;;; precision in the IEEE layout, but no rounding (mantissas truncate),
;;; no NaN, infinity or denormals (a biased exponent of 0 is zero) and
;;; no flags. A zero result is +0, overflow clamps to the largest float
;;; of the sign (7F7FFFFF), so no result has exponent FF and no operand
;;; should, and underflow gives +0. FMUL drops the low by low partial
;;; product.
;;;
;;; A and the result are in D:X, the high word in D; B is the float Y
;;; points to. Each entry may change D, X and Y, keeps SP and uses no
;;; memory but its frame on the stack; FCMP keeps every register.


;;; FADD's exits, before it to be in reach
fadd_b_zero:                    ; B=0: A, or +0 for a zero A
        tbeq    a,fadd_zero
fadd_l:                         ; S is lost: L
        ldd     FA_L,sp
        ldx     FA_L+2,sp
        leas    FA_N,sp
        rts
fadd_a_zero:                    ; A=0: B
        ldd     FA_S,sp
        ldx     FA_S+2,sp
        leas    FA_N,sp
        rts
fadd_zero:
        clra
        clrb
        ldx     #0
        leas    FA_N,sp
        rts
fadd_clamp:                     ; D=sign and exponent FF*$80
        anda    #$80
        oraa    #$7F
        ldab    #$7F
        ldx     #$FFFF
        leas    FA_N,sp
        rts

;;; A=A-B, as A+(-B)
ffp_fsub:
        pshx
        pshd                    ; A
        ldd     0,y
        eora    #$80
        ldx     2,y
        pshx
        pshd                    ; -B, below A
        lsld
        tab                     ; B=-B's exponent
        ldaa    5,sp
        lsla
        ldaa    4,sp
        rola                    ; A=A's exponent
        bra     fadd_exponents

;;; A=A+B
;;; A and B go on the stack, and the larger magnitude L above the smaller
;;; S. Mantissas add as 32 bits, the low byte a guard for what S loses
;;; to its alignment.
FA_M:   equ     0               ; S's mantissa aligned, m2:m1:m0 and a guard
FA_S:   equ     4               ; S
FA_L:   equ     8               ; L
FA_N:   equ     12              ; frame size
ffp_fadd:
        pshx
        pshd                    ; A
        lsld                    ; A=A's exponent
        ldab    1,y
        lslb
        ldab    0,y
        rolb                    ; B=B's exponent
        movw    2,y,2,-sp
        movw    0,y,2,-sp       ; B, below A
fadd_exponents:
        leas    -FA_S,sp
        tbeq    b,fadd_b_zero
        tbeq    a,fadd_a_zero
        sba                     ; A=exponent difference
        lbeq    fadd_same
        bcc     fadd_ordered    ; A is L
        nega
        ldx     FA_S,sp         ; B is L: swap
        ldy     FA_L,sp
        stx     FA_L,sp
        sty     FA_S,sp
        ldx     FA_S+2,sp
        ldy     FA_L+2,sp
        stx     FA_L+2,sp
        sty     FA_S+2,sp
fadd_ordered:
        cmpa    #25
        bhs     fadd_l          ; S is lost
        tfr     a,x             ; X=places to align S
        ldaa    FA_L,sp
        eora    FA_S,sp
        bmi     fadd_sub_align
;;; L+S, S's mantissa shifted right in D and m0, the guard dropping out
        ldaa    FA_S+3,sp
        staa    FA_M+2,sp       ; m0
        ldd     FA_S+1,sp
        oraa    #$80            ; m2:m1
        cpx     #8
        bhs     fadd_add_bytes
fadd_add_bits:
        lsrd
        ror     FA_M+2,sp
        dbne    x,fadd_add_bits
fadd_add:
        std     FA_M,sp
fadd_add_aligned:
        ldab    FA_L+3,sp
        addb    FA_M+2,sp
        stab    FA_M+3,sp
        ldd     FA_L+1,sp
        oraa    #$80
        adcb    FA_M+1,sp
        adca    FA_M,sp
        bcs     fadd_carry
        stab    FA_M+2,sp
        ldx     FA_M+2,sp       ; the low word
        anda    #$7F
        staa    FA_M,sp
        ldd     FA_L,sp
        andb    #$80
        orab    FA_M,sp         ; L's sign and exponent
        leas    FA_N,sp
        rts
fadd_carry:                     ; carry out: one place right
        rora
        rorb
        ror     FA_M+3,sp
        stab    FA_M+2,sp
        anda    #$7F
        staa    FA_M,sp
        ldd     FA_L,sp
        andb    #$80
        addd    #$80            ; exponent+1
        cpd     #$7F80
        lbeq    fadd_clamp
        cpd     #$FF80
        lbeq    fadd_clamp
        orab    FA_M,sp
        ldx     FA_M+2,sp
        leas    FA_N,sp
        rts
fadd_add_bytes:                 ; 8 places or more
        cpx     #16
        bhs     fadd_add_bytes2
        stab    FA_M+2,sp
        tab
        clra                    ; 0:m2, m1
        leax    -8,x
        tbeq    x,fadd_add
        bra     fadd_add_bits
fadd_add_bytes2:
        staa    FA_M+2,sp
        clra
        clrb                    ; 0:0, m2
        leax    -16,x
        tbeq    x,fadd_add
        bra     fadd_add_bits

;;; L-S, S's mantissa and its guard shifted right in D and FA_M+2
fadd_sub_align:
        ldaa    FA_S+3,sp
        clrb
        std     FA_M+2,sp       ; m0, the guard
        ldd     FA_S+1,sp
        oraa    #$80            ; m2:m1
        cpx     #8
        bhs     fadd_sub_bytes
fadd_sub_bits:
        lsrd
        ror     FA_M+2,sp
        ror     FA_M+3,sp
        dbne    x,fadd_sub_bits
fadd_sub:
        std     FA_M,sp
fadd_sub_aligned:
        clra
        suba    FA_M+3,sp
        staa    FA_M+3,sp
        ldaa    FA_L+3,sp
        sbca    FA_M+2,sp
        staa    FA_M+2,sp
        ldd     FA_L+1,sp
        oraa    #$80
        sbcb    FA_M+1,sp
        sbca    FA_M,sp
        bpl     fadd_norm
        stab    FA_M+1,sp
        ldx     FA_M+1,sp       ; the low word
        anda    #$7F
        staa    FA_M,sp
        ldd     FA_L,sp
        andb    #$80
        orab    FA_M,sp         ; L's sign and exponent
        leas    FA_N,sp
        rts
fadd_sub_bytes:                 ; 8 places or more
        std     FA_M,sp
        cpx     #16
        bhs     fadd_sub_bytes2
        ldd     FA_M+1,sp
        std     FA_M+2,sp       ; m1, m0 as the guard
        ldab    FA_M,sp
        clra                    ; 0:m2
        leax    -8,x
        tbeq    x,fadd_sub
        bra     fadd_sub_bits
fadd_sub_bytes2:
        std     FA_M+2,sp       ; m2, m1 as the guard
        clra
        clrb                    ; 0:0
        leax    -16,x
        tbeq    x,fadd_sub
        bra     fadd_sub_bits

;;; Not normalized: D:FA_M+2:FA_M+3 left until D's top bit is set, Y
;;; counting the places*$80
fadd_norm:
        ldy     #0
        tsta
        bne     fadd_norm_bits
fadd_norm_byte:
        tstb
        bne     fadd_norm_shift
        ldx     FA_M+2,sp
        lbeq    fadd_zero       ; L=S
fadd_norm_shift:                ; a byte left
        tba
        ldab    FA_M+2,sp
        ldx     FA_M+3,sp       ; the guard, and junk
        stx     FA_M+2,sp
        clr     FA_M+3,sp
        leay    8*$80,y
        tsta
        beq     fadd_norm_byte
        bmi     fadd_norm_done
fadd_norm_bits:
        leay    $80,y
        lsl     FA_M+3,sp
        rol     FA_M+2,sp
        rolb
        rola
        bpl     fadd_norm_bits
fadd_norm_done:
        std     FA_M,sp
        sty     FA_S,sp
        ldd     FA_L,sp
        anda    #$7F
        andb    #$80            ; L's exponent*$80
        subd    FA_S,sp
        lble    fadd_zero       ; underflow
        std     FA_S,sp         ; the result's
        ldaa    FA_M,sp
        anda    #$7F
        oraa    FA_S+1,sp
        tab
        ldaa    FA_L,sp
        anda    #$80
        oraa    FA_S,sp
        ldx     FA_M+1,sp       ; the low word
        leas    FA_N,sp
        rts

;;; Exponents alike: no alignment, and for a difference the larger
;;; mantissa to L
fadd_same:
        ldd     FA_S+1,sp
        oraa    #$80
        std     FA_M,sp
        ldaa    FA_S+3,sp
        clrb
        std     FA_M+2,sp       ; S's mantissa, the guard 0
        ldaa    FA_L,sp
        eora    FA_S,sp
        lbpl    fadd_add_aligned
        ldd     FA_L+1,sp
        cpd     FA_S+1,sp
        bne     fadd_same_order
        ldaa    FA_L+3,sp
        cmpa    FA_S+3,sp
fadd_same_order:
        lbhs    fadd_sub_aligned
        ldd     FA_L+1,sp       ; B's is larger: A's to FA_M, B to L
        oraa    #$80
        std     FA_M,sp
        ldaa    FA_L+3,sp
        staa    FA_M+2,sp
        ldx     FA_S,sp
        stx     FA_L,sp
        ldx     FA_S+2,sp
        stx     FA_L+2,sp
        lbra    fadd_sub_aligned

;;; A=A*B
;;; With A's mantissa A1:A0, A1 16 bits and A0 8, and B's B1:B0, the
;;; product is A1*B1+(A1*B0+A0*B1)/2^8, each of the last two truncated
;;; to its high word: three EMULs, or two for a square.
ffp_fmul:
        cpx     2,y
        bne     fmul_general
        cpd     0,y
        bne     fmul_general
;;; A*A: A1*A1+2*(A1*A0/2^8), its exponent 2*e-126 for a product from
;;; 2^31 or 2*e-127 below; e from 64 to 190 keeps both from 1 to 254.
        lsld                    ; A=exponent
        cmpa    #64
        blo     fmul_zero       ; underflow
        cmpa    #190
        bhi     fmul_sq_clamp   ; overflow
        sec
        rorb                    ; B=a2, the hidden bit and the top 7
        pshx                    ; A1's low byte, A0
        exg     a,x             ; X=exponent
        tba
        ldab    0,sp
        tfr     d,y             ; Y=A1
        ldaa    1,sp
        sty     0,sp
        clrb                    ; D=A0*2^8
        emul                    ; Y=A1*A0/2^8
        ldd     0,sp
        sty     0,sp
        tfr     d,y
        emul                    ; Y:D=A1*A1
        addd    0,sp
        bcc     fmul_sq_c1
        iny
fmul_sq_c1:
        addd    0,sp
        bcc     fmul_sq_c2
        iny
fmul_sq_c2:
        exg     d,y             ; D=product's high word, Y its low
        tsta
        bmi     fmul_sq_normal
        exg     d,y             ; one place left
        lsld
        exg     d,y
        rolb
        rola
        std     0,sp
        tfr     y,d
        tab
        ldaa    1,sp
        exg     d,x             ; X=the low word, B=exponent
        tba
        suba    #64             ; 2*e-127: exponent bit 0 set
        ldab    0,sp
        leas    2,sp
        rts
fmul_sq_normal:                 ; 2*e-126: exponent bit 0 clear
        std     0,sp
        tfr     y,d
        tab
        ldaa    1,sp
        exg     d,x
        tba
        suba    #63
        ldab    0,sp
        andb    #$7F
        leas    2,sp
        rts

;;; FMUL's exits, between its two halves to be in reach
fmul_zero_g:                    ; the general frame
        leas    FM_N,sp
fmul_zero:
        clra
        clrb
        ldx     #0
        rts
fmul_sq_clamp:
        ldd     #$7F7F
        ldx     #$FFFF
        rts
fmul_overflow:
        ldaa    FM_SG,sp
        oraa    #$7F
        ldab    #$7F
        ldx     #$FFFF
        leas    FM_N,sp
        rts

;;; A*B
FM_T:   equ     0               ; A0*B1/2^8, then the product's high word
FM_U:   equ     2               ; A1*B0/2^8
FM_E:   equ     4               ; result exponent if the product is below 2^31
FM_B1:  equ     6               ; B1
FM_SG:  equ     8               ; result sign, bit 7
FM_A:   equ     10              ; A
FM_N:   equ     14              ; frame size
fmul_general:
        pshx
        pshd                    ; A
        leas    -FM_A,sp
        lsld                    ; A=A's exponent
        tbeq    a,fmul_zero_g
        tab
        clra
        subd    #127
        std     FM_E,sp
        ldd     0,y
        lsld                    ; A=B's exponent
        tbeq    a,fmul_zero_g
        tab
        clra
        addd    FM_E,sp
        std     FM_E,sp         ; sum of exponents-127
        ldaa    0,y
        eora    FM_A,sp
        anda    #$80
        staa    FM_SG,sp
        ldd     1,y
        oraa    #$80
        std     FM_B1,sp
        ldaa    3,y
        clrb
        tfr     d,y             ; Y=B0*2^8
        ldd     FM_A+1,sp
        oraa    #$80
        tfr     d,x             ; X=A1
        emul                    ; Y=A1*B0/2^8
        sty     FM_U,sp
        ldy     FM_B1,sp
        ldaa    FM_A+3,sp
        clrb                    ; D=A0*2^8
        emul                    ; Y=A0*B1/2^8
        sty     FM_T,sp
        ldy     FM_B1,sp
        tfr     x,d
        emul                    ; Y:D=A1*B1
        addd    FM_T,sp
        bcc     fmul_c1
        iny
fmul_c1:
        addd    FM_U,sp
        bcc     fmul_c2
        iny
fmul_c2:
        exg     d,y             ; D=product's high word, Y its low
        ldx     FM_E,sp
        tsta
        bmi     fmul_normal
        exg     d,y             ; one place left
        lsld
        exg     d,y
        rolb
        rola
        bra     fmul_range
fmul_normal:
        inx
fmul_range:
        cpx     #0
        lble    fmul_zero_g     ; exponent<=0
        cpx     #254
        bgt     fmul_overflow   ; exponent>=FF
        std     FM_T,sp
        tfr     y,d
        tab
        ldaa    FM_T+1,sp
        exg     d,x             ; X=the low word, B=exponent
        tba
        ldab    FM_T,sp
        lslb                    ; the hidden bit out
        lsra
        rorb                    ; exponent bit 0
        oraa    FM_SG,sp
        leas    FM_N,sp
        rts
