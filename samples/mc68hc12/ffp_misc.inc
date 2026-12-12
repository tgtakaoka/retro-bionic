;;; -*- mode: asm; mode: flyspell-prog; -*-

;;; FDIV, FCMP, FLTI, FLTL, FIXI and FIXL of our own fast floating point
;;; (ffp.inc).

;;; FDIV's exits, before it to be in reach
fdiv_zero:
        clra
        clrb
        ldx     #0
        leas    FD_N,sp
        rts
fdiv_clamp:
        ldaa    FD_SG,sp
        oraa    #$7F
        ldab    #$7F
        ldx     #$FFFF
        leas    FD_N,sp
        rts

;;; A=A/B; B=0 clamps, then A=0 gives 0
;;; Restoring division of the 24-bit mantissas, one quotient bit a step.
FD_R:   equ     0               ; remainder, 4 bytes
FD_Q:   equ     4               ; quotient, 3 bytes
FD_B2:  equ     7               ; B's top mantissa byte
FD_E:   equ     8               ; result exponent
FD_SG:  equ     10              ; result sign, bit 7
FD_K:   equ     11              ; steps left
FD_A:   equ     12              ; A
FD_N:   equ     16              ; frame size
ffp_fdiv:
        pshx
        pshd                    ; A
        leas    -FD_A,sp
        eora    0,y
        anda    #$80
        staa    FD_SG,sp
        ldd     0,y
        lsld                    ; A=B's exponent
        tbeq    a,fdiv_clamp    ; B=0
        tab
        clra
        std     FD_E,sp
        ldd     FD_A,sp
        lsld                    ; A=A's exponent
        tbeq    a,fdiv_zero     ; A=0
        tab
        clra
        subd    FD_E,sp
        addd    #127
        std     FD_E,sp         ; exponent difference+127
        ldab    1,y
        orab    #$80
        stab    FD_B2,sp
        clr     FD_R,sp
        ldd     FD_A+1,sp
        oraa    #$80
        std     FD_R+1,sp
        ldaa    FD_A+3,sp
        staa    FD_R+3,sp       ; A's mantissa
        ldd     1,y
        oraa    #$80
        cpd     FD_R+1,sp
        bne     fdiv_order
        ldaa    3,y
        cmpa    FD_R+3,sp
fdiv_order:
        bls     fdiv_start      ; B's mantissa<=A's
        lsl     FD_R+3,sp
        rol     FD_R+2,sp
        rol     FD_R+1,sp
        rol     FD_R,sp
        ldx     FD_E,sp
        dex
        stx     FD_E,sp
fdiv_start:
        ldaa    #24
        staa    FD_K,sp
fdiv_loop:
        ldd     FD_R+2,sp
        subd    2,y
        tfr     d,x
        ldaa    FD_R+1,sp
        sbca    FD_B2,sp
        ldab    FD_R,sp
        sbcb    #0
        bcs     fdiv_shift      ; C=1: no quotient bit
        stx     FD_R+2,sp
        staa    FD_R+1,sp
        stab    FD_R,sp
fdiv_shift:                     ; quotient bit=NOT C
        rol     FD_Q+2,sp
        rol     FD_Q+1,sp
        rol     FD_Q,sp
        lsl     FD_R+3,sp
        rol     FD_R+2,sp
        rol     FD_R+1,sp
        rol     FD_R,sp
        dec     FD_K,sp
        bne     fdiv_loop
        com     FD_Q,sp
        com     FD_Q+1,sp
        com     FD_Q+2,sp
        ldd     FD_E,sp
        cpd     #0
        lble    fdiv_zero       ; exponent<=0
        cpd     #255
        lbge    fdiv_clamp      ; exponent>=FF
        ldaa    FD_Q,sp
        lsla                    ; drop the hidden bit
        lsrb
        rora
        orab    FD_SG,sp
        exg     a,b
        ldx     FD_Q+1,sp
        leas    FD_N,sp
        rts

;;; Compare A with B, the flags set as by CPD of signed integers: any
;;; float of exponent 0 is zero. Two positive floats of exponents from 2
;;; with high words that differ compare as those words.
ffp_fcmp:
        bita    #$FF
        bmi     fcmp_slow
        beq     fcmp_slow
        brclr   0,y,#$FF,fcmp_slow
        brset   0,y,#$80,fcmp_slow
        cpd     0,y
        beq     fcmp_slow
        rts
fcmp_slow:
        pshd
        pshx
        ldd     0,y
        bsr     fcmp_key
        pshd                    ; B's high word as a signed key
        ldd     4,sp
        bsr     fcmp_key        ; A's
        cpd     0,sp
        bne     fcmp_exit
        cpd     #0
        beq     fcmp_exit       ; both zero
        bmi     fcmp_neg
        ldd     2,y             ; unsigned low words as signed
        eora    #$80
        std     0,sp
        ldd     2,sp
        eora    #$80
        cpd     0,sp
        bra     fcmp_exit
fcmp_neg:
        ldd     2,y             ; and reversed
        eora    #$7F
        eorb    #$FF
        std     0,sp
        ldd     2,sp
        eora    #$7F
        eorb    #$FF
        cpd     0,sp
fcmp_exit:
        leas    2,sp
        pulx
        puld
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

;;; A=float(D)
ffp_flti:
        ldx     #141*$80        ; sign and exponent-1 of D*2^-16
        cpd     #0
        beq     flti_zero
        bpl     flti_pos
        coma
        comb
        addd    #1
        ldx     #$8000+141*$80
flti_pos:
        tsta
        bne     flti_bits
        exg     a,b
        leax    -8*$80,x
flti_bits:
        tsta
        bmi     flti_pack
flti_loop:
        leax    -$80,x
        lsld
        bpl     flti_loop
flti_pack:
        tfr     d,y
        tab
        clra
        leax    d,x             ; the hidden bit adds 1 to the exponent
        tfr     y,d
        tba
        clrb
        exg     d,x
        rts
flti_zero:
        tfr     d,x
        rts

;;; A=float(D:X)
ffp_fltl:
        pshx
        pshd
        ldy     #157*$80        ; sign and exponent-1 of D:X*2^-32
        tsta
        bpl     fltl_pos
        ldd     #0
        subd    2,sp
        std     2,sp
        ldd     #0
        sbcb    1,sp
        sbca    0,sp
        std     0,sp
        ldy     #$8000+157*$80
fltl_pos:
        ldd     0,sp
        bne     fltl_byte
        ldd     2,sp
        beq     fltl_zero
        std     0,sp
        clr     2,sp
        clr     3,sp
        leay    -16*$80,y
fltl_byte:
        ldaa    0,sp
        bne     fltl_bits
        ldd     1,sp
        std     0,sp
        ldaa    3,sp
        staa    2,sp
        clr     3,sp
        leay    -8*$80,y
fltl_bits:
        ldaa    0,sp
        bmi     fltl_pack
fltl_loop:
        leay    -$80,y
        lsl     3,sp
        rol     2,sp
        rol     1,sp
        rol     0,sp
        bpl     fltl_loop
fltl_pack:
        ldx     1,sp            ; the next two bytes
        ldab    0,sp
        clra
        leay    d,y             ; the hidden bit adds 1 to the exponent
        tfr     y,d
        leas    4,sp
        rts
fltl_zero:
        ldx     #0
        leas    4,sp
        rts

;;; D=int(A), truncated toward zero, clamped
ffp_fixi:
        pshd
        pshx
        lsld                    ; A=exponent
        cmpa    #127
        blo     fixi_zero       ; |A|<1
        cmpa    #142
        bhs     fixi_clamp
        nega
        adda    #142
        tfr     a,y             ; 1 to 15 places right
        ldaa    3,sp
        oraa    #$80
        ldab    0,sp            ; the high 16 bits of the mantissa
fixi_loop:
        lsrd
        dbne    y,fixi_loop
        tst     2,sp
        bpl     fixi_exit
        coma
        comb
        addd    #1
fixi_exit:
        leas    4,sp
        rts
fixi_zero:
        clra
        clrb
        leas    4,sp
        rts
fixi_clamp:
        ldd     #$7FFF
        tst     2,sp
        bpl     fixi_exit
        ldd     #$8000
        leas    4,sp
        rts

;;; D:X=int(A), truncated toward zero, clamped
ffp_fixl:
        pshx
        pshd
        lsld                    ; A=exponent
        cmpa    #127
        blo     fixl_zero       ; |A|<1
        cmpa    #158
        bhs     fixl_clamp
        nega
        adda    #158
        tfr     a,y             ; 1 to 31 places right
        leas    -4,sp
        ldaa    5,sp
        oraa    #$80
        staa    0,sp
        ldd     6,sp
        std     1,sp
        clr     3,sp            ; the mantissa*2^8
fixl_bytes:
        cpy     #8
        blo     fixl_bits
        leay    -8,y
        ldd     1,sp
        std     2,sp
        ldaa    0,sp
        staa    1,sp
        clr     0,sp
        bra     fixl_bytes
fixl_bits:
        tbeq    y,fixl_sign
fixl_loop:
        lsr     0,sp
        ror     1,sp
        ror     2,sp
        ror     3,sp
        dbne    y,fixl_loop
fixl_sign:
        ldd     0,sp
        ldx     2,sp
        tst     4,sp
        bpl     fixl_exit
        ldd     #0
        subd    2,sp
        tfr     d,x
        ldd     #0
        sbcb    1,sp
        sbca    0,sp
fixl_exit:
        leas    8,sp
        rts
fixl_zero:
        clra
        clrb
        ldx     #0
        leas    4,sp
        rts
fixl_clamp:
        ldd     #$7FFF
        ldx     #$FFFF
        tst     0,sp
        bpl     fixl_clamp_exit
        ldd     #$8000
        ldx     #0
fixl_clamp_exit:
        leas    4,sp
        rts
