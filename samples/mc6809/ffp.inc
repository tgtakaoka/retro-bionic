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
;;; points to. Each entry may change D, X, Y and U, keeps S and DP and
;;; uses no memory but its frame on S; FCMP keeps every register.

;;; A=A-B, as A+(-B)
ffp_fsub:
        pshs    x,d
        ldd     ,y
        eora    #$80
        ldx     2,y
        pshs    x,d             ; -B
        leay    ,s
        ldd     4,s
        ldx     6,s
        bsr     ffp_fadd
        leas    8,s
        rts

;;; FADD's early exits, before it to be in reach
;;; A is zero: B, or +0 for a zero B
fadd_a_zero:
        ldb     1,y
        lslb
        ldb     ,y
        rolb
        beq     fadd_zero
        ldd     ,y
        ldx     2,y
        leas    FA_A+4,s
        rts
;;; B is zero: A
fadd_b_zero:
        ldd     FA_A,s
        ldx     FA_A+2,s
        leas    FA_A+4,s
        rts
;;; The smaller is lost: the larger
fadd_x:
        ldd     ,x
        ldx     2,x
        leas    FA_A+4,s
        rts
fadd_zero:
        clra
        clrb
        tfr     d,x
        leas    FA_A+4,s
        rts

;;; A=A+B
;;; Mantissas add as 32 bits, the low byte a guard for what the smaller
;;; operand loses to its alignment. X points to the larger operand, Y to
;;; the smaller.
FA_SG:  equ     0               ; result sign, bit 7
FA_E7:  equ     1               ; result exponent*$80
FA_M:   equ     3               ; the smaller mantissa aligned, 4 bytes
FA_A:   equ     7               ; A
ffp_fadd:
        pshs    x,d
        leas    -FA_A,s
        lslb
        rola                    ; A=A's exponent
        beq     fadd_a_zero
        ldb     1,y
        lslb
        ldb     ,y
        rolb                    ; B=B's exponent
        beq     fadd_b_zero
        leax    FA_A,s
        stb     FA_SG,s
        suba    FA_SG,s         ; A=exponent difference
        bhs     fadd_ordered
        nega
        exg     x,y             ; B is larger
fadd_ordered:
        cmpa    #25
        bhs     fadd_x          ; the smaller is lost
        tsta
        bne     fadd_signed
        ldb     ,x              ; the same exponents
        eorb    ,y
        bpl     fadd_signed
        ldd     1,x             ; and a subtraction: the larger mantissa
        cmpd    1,y             ; to X
        bhi     fadd_signed0
        blo     fadd_swap
        lda     3,x
        cmpa    3,y
        bhs     fadd_signed0
fadd_swap:
        exg     x,y
fadd_signed0:
        clra
fadd_signed:
        ldb     ,x
        andb    #$80
        stb     FA_SG,s         ; result sign
        ldb     ,x
        andb    #$7F
        stb     FA_E7,s
        ldb     1,x
        andb    #$80
        stb     FA_E7+1,s       ; result exponent*$80
        tsta
        beq     fadd_same
        cmpa    #8
        bhs     fadd_bytes
        lsla
        ldu     #fadd_shifts
        ldu     a,u             ; U=bit shifts
        lda     3,y             ; m0:0
        clrb
        std     FA_M+2,s
        ldd     1,y
        ora     #$80            ; m2:m1
        jmp     ,u
fadd_same:
        lda     3,y             ; m0:0
        clrb
        std     FA_M+2,s
        ldd     1,y
        ora     #$80            ; m2:m1
        bra     fadd_aligned
fadd_bytes:
        tfr     a,b
        andb    #7
        lslb
        ldu     #fadd_shifts
        ldu     b,u
        cmpa    #16
        bhs     fadd_bytes2
        ldd     2,y             ; m1:m0
        std     FA_M+2,s
        ldb     1,y
        orb     #$80
        clra                    ; 0:m2
        jmp     ,u
fadd_bytes2:
        cmpa    #24
        bhs     fadd_bytes3
        ldd     1,y
        ora     #$80            ; m2:m1
        std     FA_M+2,s
        clra
        clrb
        jmp     ,u
fadd_bytes3:
        ldb     1,y
        orb     #$80
        clra                    ; 0:m2
        std     FA_M+2,s
        clrb
        jmp     ,u

fadd_shifts:
        fdb     fadd_aligned,fadd_shift1,fadd_shift2,fadd_shift3
        fdb     fadd_shift4,fadd_shift5,fadd_shift6,fadd_shift7

fadd_shift7:
        lsra
        rorb
        ror     FA_M+2,s
        ror     FA_M+3,s
fadd_shift6:
        lsra
        rorb
        ror     FA_M+2,s
        ror     FA_M+3,s
fadd_shift5:
        lsra
        rorb
        ror     FA_M+2,s
        ror     FA_M+3,s
fadd_shift4:
        lsra
        rorb
        ror     FA_M+2,s
        ror     FA_M+3,s
fadd_shift3:
        lsra
        rorb
        ror     FA_M+2,s
        ror     FA_M+3,s
fadd_shift2:
        lsra
        rorb
        ror     FA_M+2,s
        ror     FA_M+3,s
fadd_shift1:
        lsra
        rorb
        ror     FA_M+2,s
        ror     FA_M+3,s
fadd_aligned:
        std     FA_M,s
        ldb     ,x
        eorb    ,y
        bmi     fadd_sub
        ldb     3,x
        addb    FA_M+2,s
        stb     FA_M+2,s
        ldd     1,x
        ora     #$80
        adcb    FA_M+1,s
        adca    FA_M,s
        bcc     fadd_pack
        rora                    ; carry out: one place right
        rorb
        ror     FA_M+2,s
        ldx     FA_E7,s
        leax    $80,x
        cmpx    #$7F80
        beq     fadd_clamp      ; exponent FF
        stx     FA_E7,s
;;; D:FA_M+2 the mantissa, its top bit set
fadd_pack:
        stb     FA_M+1,s
        anda    #$7F
        ora     FA_E7+1,s
        tfr     a,b
        lda     FA_E7,s
        ora     FA_SG,s
        ldx     FA_M+1,s
        leas    FA_A+4,s
        rts
fadd_clamp:
        lda     FA_SG,s
        ora     #$7F
        ldb     #$7F
        ldx     #$FFFF
        leas    FA_A+4,s
        rts

fadd_sub:
        clra
        suba    FA_M+3,s
        sta     FA_M+3,s
        lda     3,x
        sbca    FA_M+2,s
        sta     FA_M+2,s
        ldd     1,x
        ora     #$80
        sbcb    FA_M+1,s
        sbca    FA_M,s
        bmi     fadd_pack       ; normalized
        ldx     FA_E7,s         ; X=result exponent*$80
        tsta
        bne     fadd_norm_bits
        tstb
        bne     fadd_norm_byte
        ldu     FA_M+2,s
        beq     fadd_sub_zero   ; A=B
fadd_norm_byte:                 ; a byte left
        stb     FA_M+1,s
        ldd     FA_M+2,s
        stb     FA_M+2,s
        clr     FA_M+3,s
        tfr     a,b
        lda     FA_M+1,s
        leax    -8*$80,x
        tsta
        beq     fadd_norm_byte
        bmi     fadd_norm_done
fadd_norm_bits:
        leax    -$80,x
        lsl     FA_M+3,s
        rol     FA_M+2,s
        rolb
        rola
        bpl     fadd_norm_bits
fadd_norm_done:
        cmpx    #0
        ble     fadd_sub_zero   ; underflow
        stx     FA_E7,s
        bra     fadd_pack
fadd_sub_zero:
        clra
        clrb
        tfr     d,x
        leas    FA_A+4,s
        rts

;;; A=A*B
;;; With A's mantissa bytes a2:a1:a0 and B's b2:b1:b0, the product is
;;; a2:a1*b2:b1 + (a2:a1*b0 + a0*b2:b1)/2^8, each of the two last
;;; truncated, eight MULs, or five for a square.
ffp_fmul:
        cmpx    2,y
        lbne    fmul_general
        cmpd    ,y
        lbne    fmul_general
;;; A*A: a2:a1*a2:a1 + 2*(a2:a1*a0)/2^8, its exponent 2*e-126 for a
;;; product from 2^31 or 2*e-127 below; e from 64 to 190 keeps both
;;; from 1 to 254.
FS_P:   equ     0               ; product, 4 bytes
FS_E:   equ     4               ; A's exponent
FS_A2:  equ     5               ; a2:a1:a0
        lslb
        rola                    ; A=exponent
        cmpa    #64
        blo     fmul_zero       ; underflow
        cmpa    #190
        bhi     fmul_sq_clamp   ; overflow
        lsrb
        orb     #$80            ; a2
        pshs    x,d
        leas    -FS_E,s
        tfr     b,a
        mul                     ; a2*a2
        std     FS_P,s
        lda     FS_A2+1,s
        ldb     FS_A2+2,s
        mul                     ; a1*a0
        tfr     a,b
        clra
        std     FS_P+2,s
        lda     FS_A2,s
        ldb     FS_A2+2,s
        mul                     ; a2*a0
        addd    FS_P+2,s
        lslb
        rola
        std     FS_P+2,s
        bcc     fmul_sq_a1
        inc     FS_P+1,s
        bne     fmul_sq_a1
        inc     FS_P,s
fmul_sq_a1:
        lda     FS_A2+1,s
        tfr     a,b
        mul                     ; a1*a1
        addd    FS_P+2,s
        std     FS_P+2,s
        bcc     fmul_sq_mid
        inc     FS_P+1,s
        bne     fmul_sq_mid
        inc     FS_P,s
fmul_sq_mid:
        lda     FS_A2,s
        ldb     FS_A2+1,s
        mul                     ; a2*a1
        lslb
        rola
        bcc     fmul_sq_mid2
        inc     FS_P,s
fmul_sq_mid2:
        addd    FS_P+1,s
        std     FS_P+1,s
        bcc     fmul_sq_pack
        inc     FS_P,s
fmul_sq_pack:
        ldd     FS_P,s
        bmi     fmul_sq_normal
        lsl     FS_P+3,s        ; 2*e-127: exponent bit 0 set
        rol     FS_P+2,s
        rolb
        rola
        stb     FS_P+1,s
        ldx     FS_P+1,s
        tfr     a,b
        lda     FS_E,s
        suba    #64
        leas    FS_E+4,s
        rts
fmul_sq_normal:                 ; 2*e-126: exponent bit 0 clear
        ldx     FS_P+1,s
        anda    #$7F
        tfr     a,b
        lda     FS_E,s
        suba    #63
        leas    FS_E+4,s
        rts

;;; FMUL's exits, between its two halves to be in reach
fmul_zero_g:                    ; the general frame
        leas    4,s
fmul_zero:
        clra
        clrb
        tfr     d,x
        rts
fmul_sq_clamp:
        ldd     #$7F7F
        ldx     #$FFFF
        rts

;;; A*B
FM_P:   equ     0               ; product, 4 bytes
FM_T:   equ     4               ; partial sum
FM_E:   equ     6               ; result exponent if the product is below 2^31
FM_SG:  equ     8               ; result sign, bit 7
FM_A2:  equ     9               ; a2:a1:a0
fmul_general:
        pshs    x,d
        lslb
        rola                    ; A=A's exponent
        beq     fmul_zero_g
        lsrb
        orb     #$80
        stb     1,s             ; a2
        ldb     ,s
        eorb    ,y
        andb    #$80
        stb     ,s              ; result sign
        ldb     1,y
        lslb
        ldb     ,y
        rolb                    ; B=B's exponent
        beq     fmul_zero_g
        leas    -FM_SG,s
        sta     FM_T,s
        clra
        addb    FM_T,s
        adca    #0
        subd    #127
        std     FM_E,s
        lda     FM_A2,s
        ldb     1,y
        orb     #$80
        mul                     ; a2*b2
        std     FM_P,s
        lda     FM_A2+1,s
        ldb     2,y
        mul                     ; a1*b1
        std     FM_P+2,s
        lda     FM_A2,s
        ldb     2,y
        mul                     ; a2*b1
        addd    FM_P+1,s
        std     FM_P+1,s
        bcc     fmul_mid
        inc     FM_P,s
fmul_mid:
        lda     FM_A2+1,s
        ldb     1,y
        orb     #$80
        mul                     ; a1*b2
        addd    FM_P+1,s
        std     FM_P+1,s
        bcc     fmul_low
        inc     FM_P,s
fmul_low:
        lda     FM_A2+1,s
        ldb     3,y
        mul                     ; a1*b0
        sta     FM_T+1,s
        lda     FM_A2+2,s
        ldb     2,y
        mul                     ; a0*b1
        adda    FM_T+1,s
        tfr     a,b
        lda     #0
        rola
        std     FM_T,s          ; the two high bytes
        lda     FM_A2,s
        ldb     3,y
        mul                     ; a2*b0
        addd    FM_T,s
        std     FM_T,s
        lda     FM_A2+2,s
        ldb     1,y
        orb     #$80
        mul                     ; a0*b2
        addd    FM_T,s
        bcc     fmul_low16
        inc     FM_P+1,s
        bne     fmul_low16
        inc     FM_P,s
fmul_low16:
        addd    FM_P+2,s
        std     FM_P+2,s
        bcc     fmul_product
        inc     FM_P+1,s
        bne     fmul_product
        inc     FM_P,s
fmul_product:
        ldx     FM_E,s
        ldd     FM_P,s
        bmi     fmul_normal
        lsl     FM_P+3,s
        rol     FM_P+2,s
        rolb
        rola
        stb     FM_P+1,s
        bra     fmul_range
fmul_normal:
        leax    1,x
fmul_range:
        cmpx    #0
        ble     fmul_underflow  ; exponent<=0
        cmpx    #254
        bgt     fmul_overflow   ; exponent>=FF
        tfr     a,b
        lslb                    ; the hidden bit out
        pshs    x
        lda     1,s
        leas    2,s
        lsra
        rorb                    ; exponent bit 0
        ora     FM_SG,s
        ldx     FM_P+1,s
        leas    FM_A2+3,s
        rts
fmul_underflow:
        clra
        clrb
        tfr     d,x
        leas    FM_A2+3,s
        rts
fmul_overflow:
        lda     FM_SG,s
        ora     #$7F
        ldb     #$7F
        ldx     #$FFFF
        leas    FM_A2+3,s
        rts
