;;; -*- mode: asm; mode: flyspell-prog; -*-

;;; Our own fast floating point, in the spirit of MC68343 FFP: single
;;; precision in the IEEE layout, but no rounding (mantissas truncate),
;;; no NaN, infinity or denormals (a biased exponent of 0 is zero) and
;;; no flags. A zero result is +0, overflow clamps to the largest float
;;; of the sign (7F7FFFFF), so no result has exponent FF and no operand
;;; should, and underflow gives +0. FMUL drops the low by low partial
;;; product.
;;;
;;; A and the result are in E:D, the high word in E; B is the float X
;;; points to. Each entry may change D, E, X and Y, keeps Z, SP and the
;;; extension fields, and uses no memory but its frame on the stack,
;;; which Y reaches; FCMP keeps every register. Data, X and Y are in
;;; bank 0, as the harness leaves them.

;;; FADD's exits, before it to be in reach
fadd_b_zero:                    ; B=0: A, or +0 for a zero A
        ldd     FA_L,y
        asld
        tsta
        beq     fadd_zero
fadd_a:                         ; A
        lde     FA_L,y
        ldd     FA_L+2,y
        ais     #FA_N
        rts
fadd_b:                         ; B
        lde     FA_S,y
        ldd     FA_S+2,y
        ais     #FA_N
        rts
fadd_zero:
        clre
        clrd
        ais     #FA_N
        rts

;;; A=A-B, as A+(-B)
ffp_fsub:
        pshm    d,e             ; A
        lde     0,x
        eore    #$8000          ; -B
        bra     fadd_push_b

;;; A=A+B
;;; A goes on the stack above B, and X points to the larger magnitude
;;; L, its hidden bit set in place once its sign and exponent are in
;;; FA_E. The smaller S's mantissa aligns in E:D as 32 bits, the low
;;; byte a guard for what S loses to its alignment.
FA_M:   equ     0               ; a mantissa, 4 bytes
FA_E:   equ     4               ; L's sign and exponent*$80
FA_OP:  equ     6               ; bit 7: subtract; then scratch
FA_S:   equ     8               ; B
FA_L:   equ     12              ; A
FA_N:   equ     16              ; frame size
ffp_fadd:
        pshm    d,e             ; A
        lde     0,x
fadd_push_b:
        ldd     2,x
        pshm    d,e             ; B, below A
        ais     #-FA_S
        tsy
        ted
        asld                    ; A=B's exponent
        tsta
        beq     fadd_b_zero
        clrb
        tde
        ldd     FA_L,y
        asld                    ; A=A's exponent
        tsta
        beq     fadd_b          ; A=0
        clrb
        xgde
        sde                     ; E=exponent difference*$100
        beq     fadd_same
        bcs     fadd_b_larger
        ted
        cmpa    #25
        bhs     fadd_a          ; B is lost
        tab
        clra
        xgdy                    ; Y=places to align B
        bra     fadd_a_l
fadd_b_larger:
        nege
        ted
        cmpa    #25
        bhs     fadd_b          ; A is lost
        tab
        clra
        xgdy                    ; Y=places to align A
        bra     fadd_b_l

;;; Exponents alike: no alignment, and for a difference the larger
;;; mantissa is L
fadd_same:
        ldy     #0
        tsx
        ldaa    FA_L,x
        eora    FA_S,x
        bpl     fadd_a_l
        ldd     FA_L+1,x
        cpd     FA_S+1,x
        bne     fadd_same_order
        ldaa    FA_L+3,x
        cmpa    FA_S+3,x
fadd_same_order:
        blo     fadd_b_l
;;; A is L, B is S
fadd_a_l:
        tsx
        ldd     FA_L,x
        andb    #$80
        std     FA_E,x          ; A's sign and exponent
        eora    FA_S,x
        staa    FA_OP,x         ; bit 7: subtract
        bset    FA_L+1,x,#$80   ; A's hidden bit
        lde     FA_S+1,x
        ore     #$8000
        ldaa    FA_S+3,x
        clrb                    ; E:D=B's mantissa*2^8
        aix     #FA_L
        bra     fadd_align
;;; B is L, A is S
fadd_b_l:
        tsx
        ldd     FA_S,x
        andb    #$80
        std     FA_E,x          ; B's sign and exponent
        eora    FA_L,x
        staa    FA_OP,x         ; bit 7: subtract
        bset    FA_S+1,x,#$80   ; B's hidden bit
        lde     FA_L+1,x
        ore     #$8000
        ldaa    FA_L+3,x
        clrb                    ; E:D=A's mantissa*2^8
        aix     #FA_S
fadd_align:                     ; Y places right
        aiy     #0
        beq     fadd_aligned
fadd_align_bit:
        lsre
        rord
        aiy     #-1
        bne     fadd_align_bit
fadd_aligned:
        tsy
        tst     FA_OP,y
        bmi     fadd_sub
        adda    3,x             ; the guard drops out of a sum
        staa    FA_M+2,y        ; r0
        adce    1,x             ; E=r2:r1
        bcs     fadd_carry
        ste     FA_M,y
;;; FA_M the mantissa, FA_E its sign and exponent
fadd_pack:
        ldab    FA_M,y
        andb    #$7F
        orab    FA_E+1,y
        ldaa    FA_E,y
        tde
        ldd     FA_M+1,y
        ais     #FA_N
        rts
fadd_carry:                     ; carry out: one place right
        rore
        ror     FA_M+2,y
        ste     FA_M,y
        ldd     FA_E,y
        addd    #$80            ; exponent+1
        std     FA_E,y
        anda    #$7F
        cpd     #$7F80
        bne     fadd_pack
        ldd     FA_E,y          ; exponent FF: clamp
        oraa    #$7F
        ldab    #$7F
        tde
        ldd     #$FFFF
        ais     #FA_N
        rts

;;; L-S, 32 bits
fadd_sub:
        ste     FA_M,y
        std     FA_M+2,y        ; S's mantissa aligned
        lde     1,x
        ldaa    3,x
        clrb                    ; E:D=L's mantissa*2^8
        subd    FA_M+2,y
        sbce    FA_M,y
        bmi     fadd_sub_pack   ; normalized
        ldx     #0              ; places left*$80
        tste
        bne     fadd_norm_bits
        tstd
        lbeq    fadd_zero       ; L=S
        tde                     ; 16 places
        clrd
        ldx     #16*$80
        tste
        bmi     fadd_norm_done
fadd_norm_bits:
        aix     #$80
        asld
        role
        bpl     fadd_norm_bits
fadd_norm_done:
        ste     FA_M,y
        std     FA_M+2,y
        stx     FA_OP,y
        ldd     FA_E,y
        anda    #$7F            ; L's exponent*$80
        subd    FA_OP,y
        lble    fadd_zero       ; underflow
        std     FA_OP,y
        ldaa    FA_E,y
        anda    #$80
        oraa    FA_OP,y
        ldab    FA_M,y
        andb    #$7F
        orab    FA_OP+1,y
        tde
        ldd     FA_M+1,y
        ais     #FA_N
        rts
fadd_sub_pack:
        ste     FA_M,y
        std     FA_M+2,y
        lbra    fadd_pack

;;; A=A*B
;;; With A's mantissa A1:A0, A1 16 bits and A0 8, and B's B1:B0, the
;;; product is A1*B1+(A1*B0+A0*B1)/2^8, each of the last two truncated
;;; to its high word: three EMULs, or two for a square.
ffp_fmul:
        cpd     2,x
        lbne    fmul_general
        cpe     0,x
        lbne    fmul_general
;;; A*A: A1*A1+2*(A1*A0/2^8), its exponent 2*e-126 for a product from
;;; 2^31 or 2*e-127 below; e from 64 to 190 keeps both from 1 to 254.
;;; An EMUL by $100 splits the low word's bytes.
        xgde                    ; D=the high word, E=the low
        asld                    ; A=exponent
        cmpa    #64
        blo     fmul_sq_zero    ; underflow
        cmpa    #190
        bhi     fmul_sq_clamp   ; overflow
        lsrb
        orab    #$80            ; B=the hidden bit and the top 7
        xgdx                    ; X=exponent:that
        txy
        ldd     #$100
        emul                    ; E=A1's low byte, D=A0*2^8
        xgdy
        tba
        clrb
        ade                     ; E=A1
        ted
        xgdy                    ; D=A0*2^8, Y=A1
        emul                    ; E=A1*A0/2^8
        xgey
        ted
        emul                    ; E:D=A1*A1
        pshm    y
        tsy
        addd    0,y
        adce    #0
        addd    0,y
        adce    #0
        bmi     fmul_sq_normal
        asld                    ; one place left
        role
        pshm    d,e
        tsy
        xgdx
        suba    #64             ; 2*e-127: exponent bit 0 set
        ldab    0,y
        tde
        ldd     1,y
        ais     #6
        rts
fmul_sq_normal:                 ; 2*e-126: exponent bit 0 clear
        pshm    d,e
        tsy
        xgdx
        suba    #63
        ldab    0,y
        andb    #$7F
        tde
        ldd     1,y
        ais     #6
        rts
fmul_sq_zero:
        clre
        clrd
        rts
fmul_sq_clamp:
        lde     #$7F7F
        ldd     #$FFFF
        rts

;;; FMUL's exits, between its two halves to be in reach
fmul_zero:
        clre
        clrd
        ais     #FM_N
        rts
fmul_overflow:
        ldaa    FM_SG,y
        oraa    #$7F
        ldab    #$7F
        tde
        ldd     #$FFFF
        ais     #FM_N
        rts

;;; A*B
FM_T:   equ     0               ; A0*B1/2^8, then the product
FM_U:   equ     2               ; A1*B0/2^8
FM_E:   equ     4               ; result exponent if the product is below 2^31
FM_B1:  equ     6               ; B1
FM_SG:  equ     8               ; result sign, bit 7
FM_A:   equ     10              ; A
FM_N:   equ     14              ; frame size
fmul_general:
        pshm    d,e             ; A
        ais     #-FM_A
        tsy
        ted
        asld                    ; A=A's exponent
        tsta
        beq     fmul_zero
        tab
        clra
        subd    #127
        std     FM_E,y
        ldd     0,x
        asld                    ; A=B's exponent
        tsta
        beq     fmul_zero
        tab
        clra
        addd    FM_E,y
        std     FM_E,y          ; sum of exponents-127
        ldaa    0,x
        eora    FM_A,y
        anda    #$80
        staa    FM_SG,y
        ldd     1,x
        oraa    #$80
        std     FM_B1,y
        lde     FM_A+1,y
        ore     #$8000          ; E=A1
        ldaa    3,x
        clrb                    ; D=B0*2^8
        emul                    ; E=A1*B0/2^8
        ste     FM_U,y
        lde     FM_B1,y
        ldaa    FM_A+3,y
        clrb                    ; D=A0*2^8
        emul                    ; E=A0*B1/2^8
        ste     FM_T,y
        lde     FM_A+1,y
        ore     #$8000
        ldd     FM_B1,y
        emul                    ; E:D=A1*B1
        addd    FM_T,y
        adce    #0
        addd    FM_U,y
        adce    #0
        bmi     fmul_normal
        asld                    ; one place left
        role
        ste     FM_T,y
        std     FM_T+2,y
        ldd     FM_E,y
        bra     fmul_range
fmul_normal:
        ste     FM_T,y
        std     FM_T+2,y
        ldd     FM_E,y
        addd    #1
fmul_range:
        lble    fmul_zero       ; exponent<=0
        cpd     #254
        lbgt    fmul_overflow   ; exponent>=FF
        tba
        ldab    FM_T,y
        aslb                    ; the hidden bit out
        lsra
        rorb                    ; exponent bit 0
        oraa    FM_SG,y
        tde
        ldd     FM_T+1,y
        ais     #FM_N
        rts
