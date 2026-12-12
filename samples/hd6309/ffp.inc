;;; -*- mode: asm; mode: flyspell-prog; -*-

;;; FADD, FSUB and FMUL of our own fast floating point for the HD6309:
;;; ../mc6809/ffp.inc's with Q-register shifts, MULD and inter-register
;;; arithmetic, to the same spec and calling convention, bit for bit.
;;; Each entry may also change W.

;;; A=A-B, as A+(-B)
ffp_fsub:
        pshs    x,d
        ldq     ,y
        eora    #$80
        pshsw
        pshs    d               ; -B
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
;;; Mantissas add as 32 bits in Q, the low byte a guard for what the
;;; smaller operand loses to its alignment. X points to the larger
;;; operand, Y to the smaller.
FA_SG:  equ     0               ; result sign, bit 7
FA_E7:  equ     1               ; result exponent*$80
FA_MH:  equ     3               ; the larger mantissa's high byte
FA_OP:  equ     4               ; bit 7: subtract
FA_A:   equ     5               ; A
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
        subr    b,a             ; A=exponent difference
        bhs     fadd_ordered
        nega
        exg     x,y             ; B is larger
fadd_ordered:
        cmpa    #25
        bhs     fadd_x          ; the smaller is lost
        ldb     ,x
        eorb    ,y
        stb     FA_OP,s
        bpl     fadd_signed
        tsta
        bne     fadd_signed
        ldd     1,x             ; the same exponents and a subtraction:
        cmpd    1,y             ; the larger mantissa to X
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
        ldb     1,x
        orb     #$80
        stb     FA_MH,s
        cmpa    #8
        bhs     fadd_bytes
        lsla
        ldu     #fadd_shifts
        ldu     a,u             ; U=bit shifts
        ldq     1,y             ; and the byte after B
        ora     #$80
        clrf                    ; m2:m1:m0:0
        jmp     ,u
fadd_bytes:
        tfr     a,b
        andb    #7
        lslb
        ldu     #fadd_shifts
        ldu     b,u
        cmpa    #16
        bhs     fadd_bytes2
        ldq     ,y
        clra
        orb     #$80            ; 0:m2:m1:m0
        jmp     ,u
fadd_bytes2:
        cmpa    #24
        bhs     fadd_bytes3
        ldd     1,y
        ora     #$80
        tfr     d,w
        clrd                    ; 0:0:m2:m1
        jmp     ,u
fadd_bytes3:
        ldb     1,y
        orb     #$80
        clra
        tfr     d,w
        clrd                    ; 0:0:0:m2
        jmp     ,u

fadd_shifts:
        fdb     fadd_aligned,fadd_shift1,fadd_shift2,fadd_shift3
        fdb     fadd_shift4,fadd_shift5,fadd_shift6,fadd_shift7

fadd_shift7:
        lsrd
        rorw
fadd_shift6:
        lsrd
        rorw
fadd_shift5:
        lsrd
        rorw
fadd_shift4:
        lsrd
        rorw
fadd_shift3:
        lsrd
        rorw
fadd_shift2:
        lsrd
        rorw
fadd_shift1:
        lsrd
        rorw
fadd_aligned:
        tst     FA_OP,s
        bmi     fadd_sub
        adde    3,x
        adcb    2,x
        adca    FA_MH,s
        bcc     fadd_pack
        rord                    ; carry out: one place right
        rorw
        ldu     FA_E7,s
        leau    $80,u
        cmpu    #$7F80
        beq     fadd_clamp      ; exponent FF
        stu     FA_E7,s
;;; Q the mantissa, its top bit set
fadd_pack:
        anda    #$7F
        ora     FA_E7+1,s
        tfr     e,f
        tfr     b,e
        tfr     w,x
        tfr     a,b
        lda     FA_E7,s
        ora     FA_SG,s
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
        comd
        comw
        addw    #1
        adcd    #0              ; minus the smaller
        adde    3,x
        adcb    2,x
        adca    FA_MH,s
        bmi     fadd_pack       ; normalized
        ldu     FA_E7,s         ; U=result exponent*$80
        tsta
        bne     fadd_norm_bits
        tstb
        bne     fadd_norm_byte
        tstw
        beq     fadd_sub_zero   ; A=B
fadd_norm_byte:                 ; a byte left
        tfr     b,a
        tfr     e,b
        tfr     f,e
        clrf
        leau    -8*$80,u
        tsta
        beq     fadd_norm_byte
        bmi     fadd_norm_done
fadd_norm_bits:
        leau    -$80,u
        addr    w,w
        rold
        bpl     fadd_norm_bits
fadd_norm_done:
        cmpu    #0
        ble     fadd_sub_zero   ; underflow
        stu     FA_E7,s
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
;;; truncated: one MULD, whose signed product the hidden bits correct,
;;; and four MULs, or two for a square.
ffp_fmul:
        cmpx    2,y
        bne     fmul_general
        cmpd    ,y
        bne     fmul_general
;;; A*A: a2:a1*a2:a1 + 2*(a2:a1*a0)/2^8, its exponent 2*e-126 for a
;;; product from 2^31 or 2*e-127 below; e from 64 to 190 keeps both
;;; from 1 to 254.
        lslb
        rola                    ; A=exponent
        cmpa    #64
        blo     fmul_zero       ; underflow
        cmpa    #190
        bhi     fmul_sq_clamp   ; overflow
        lsrb
        orb     #$80            ; a2
        pshs    x,d             ; e:a2:a1:a0
        lda     2,s
        ldb     3,s
        mul                     ; a1*a0
        tfr     a,f
        clre
        lda     1,s
        ldb     3,s
        mul                     ; a2*a0
        addr    w,d
        lsld
        tfr     d,u             ; X:U=2*(a2:a1*a0)/2^8
        ldx     #0
        bcc     fmul_sq_muld
        leax    1,x
fmul_sq_muld:
        ldd     1,s
        muld    1,s
        addd    1,s
        addd    1,s             ; a2:a1*a2:a1
        addr    u,w
        adcr    x,d             ; the product
        bmi     fmul_sq_normal
        addr    w,w             ; 2*e-127: exponent bit 0 set
        rold
        tfr     e,f
        tfr     b,e
        tfr     w,x
        tfr     a,b
        lda     ,s
        suba    #64
        leas    4,s
        rts
fmul_sq_normal:                 ; 2*e-126: exponent bit 0 clear
        tfr     e,f
        tfr     b,e
        tfr     w,x
        anda    #$7F
        tfr     a,b
        lda     ,s
        suba    #63
        leas    4,s
        rts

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
FM_B1:  equ     0               ; b2:b1
FM_E:   equ     2               ; result exponent if the product is below 2^31
FM_SG:  equ     4               ; result sign, bit 7
FM_A2:  equ     5               ; a2:a1:a0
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
        tfr     a,f
        clre
        clra
        addr    w,d
        subd    #127
        pshs    d
        ldd     1,y
        ora     #$80
        pshs    d               ; b2:b1
        lda     FM_A2+1,s
        ldb     3,y
        mul                     ; a1*b0
        tfr     a,f
        clre
        lda     FM_A2+2,s
        ldb     FM_B1+1,s
        mul                     ; a0*b1
        tfr     a,b
        clra
        addr    d,w             ; the two high bytes
        lda     FM_A2,s
        ldb     3,y
        mul                     ; a2*b0
        addr    d,w
        lda     FM_A2+2,s
        ldb     FM_B1,s
        mul                     ; a0*b2
        addr    d,w
        tfr     w,u             ; X:U=(a2:a1*b0+a0*b2:b1)/2^8
        ldx     #0
        bcc     fmul_muld
        leax    1,x
fmul_muld:
        ldd     FM_A2,s
        muld    FM_B1,s
        addd    FM_A2,s
        addd    FM_B1,s         ; a2:a1*b2:b1
        addr    u,w
        adcr    x,d             ; the product
        bmi     fmul_normal
        addr    w,w
        rold
        ldx     FM_E,s
        bra     fmul_range
fmul_normal:
        ldx     FM_E,s
        leax    1,x
fmul_range:
        cmpx    #0
        ble     fmul_underflow  ; exponent<=0
        cmpx    #254
        bgt     fmul_overflow   ; exponent>=FF
        stx     FM_E,s
        tfr     e,f
        tfr     b,e
        tfr     w,x
        tfr     a,b
        lslb                    ; the hidden bit out
        lda     FM_E+1,s
        lsra
        rorb                    ; exponent bit 0
        ora     FM_SG,s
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
