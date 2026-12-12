;;; -*- mode: asm; mode: flyspell-prog; -*-

;;; FDIV, FCMP, FLTI, FLTL, FIXI and FIXL of our own fast floating point
;;; (ffp.inc).

;;; FDIV's exits, before it to be in reach
fdiv_zero:
        clre
        clrd
        ais     #FD_N
        rts
fdiv_clamp:
        ldaa    FD_SG,y
        oraa    #$7F
        ldab    #$7F
        tde
        ldd     #$FFFF
        ais     #FD_N
        rts

;;; A=A/B; B=0 clamps, then A=0 gives 0
;;; Restoring division of the 24-bit mantissas in E:D, one quotient bit
;;; a step, shifted into FD_Q inverted.
FD_Q:   equ     0               ; quotient, 4 bytes
FD_B:   equ     4               ; B's mantissa, 4 bytes
FD_E:   equ     8               ; result exponent
FD_SG:  equ     10              ; result sign, bit 7
FD_A:   equ     12              ; A
FD_N:   equ     16              ; frame size
ffp_fdiv:
        pshm    d,e             ; A
        ais     #-FD_A
        tsy
        ldaa    FD_A,y
        eora    0,x
        anda    #$80
        staa    FD_SG,y
        ldd     0,x
        asld                    ; A=B's exponent
        tsta
        beq     fdiv_clamp      ; B=0
        tab
        clra
        std     FD_E,y
        ldd     FD_A,y
        asld                    ; A=A's exponent
        tsta
        beq     fdiv_zero       ; A=0
        tab
        clra
        subd    FD_E,y
        addd    #127
        std     FD_E,y          ; exponent difference+127
        ldd     2,x
        std     FD_B+2,y
        ldab    1,x
        orab    #$80
        clra
        std     FD_B,y          ; B's mantissa
        ldab    FD_A+1,y
        orab    #$80
        clra
        tde
        ldd     FD_A+2,y        ; E:D=A's mantissa
        cpe     FD_B,y
        bne     fdiv_order
        cpd     FD_B+2,y
fdiv_order:
        bhs     fdiv_start      ; B's mantissa<=A's
        asld
        role
        decw    FD_E,y
fdiv_start:
        ldx     #24
fdiv_loop:
        subd    FD_B+2,y
        sbce    FD_B,y
        bcc     fdiv_shift      ; C=0: a quotient bit
        addd    FD_B+2,y        ; restore, C=1: none
        adce    FD_B,y
fdiv_shift:                     ; quotient bit=NOT C
        rolw    FD_Q+2,y
        rolw    FD_Q,y
        asld
        role
        aix     #-1
        bne     fdiv_loop
        comw    FD_Q,y
        comw    FD_Q+2,y
        ldd     FD_E,y
        lble    fdiv_zero       ; exponent<=0
        cpd     #255
        lbge    fdiv_clamp      ; exponent>=FF
        ldaa    FD_Q+1,y
        lsla                    ; drop the hidden bit
        lsrb
        rora
        orab    FD_SG,y
        xgab
        tde
        ldd     FD_Q+2,y
        ais     #FD_N
        rts

;;; Compare A with B, the flags set as by CPE then CPD of signed
;;; integers: any float of exponent 0 is zero. Two positive floats of
;;; exponents from 2 with high words that differ compare as those words.
ffp_fcmp:
        tste
        bmi     fcmp_slow
        cpe     #$0100
        blo     fcmp_slow
        brclr   0,x,#$FF,fcmp_slow
        brset   0,x,#$80,fcmp_slow
        cpe     0,x
        beq     fcmp_slow
        rts
fcmp_slow:
        pshm    d,e,y
        ais     #-2
        tsy                     ; scratch at 0, Y at 2, E at 4, D at 6
        ldd     0,x
        bsr     fcmp_key
        std     0,y             ; B's high word as a signed key
        ldd     4,y
        bsr     fcmp_key        ; A's
        cpd     0,y
        bne     fcmp_exit
        cpd     #0
        beq     fcmp_exit       ; both zero
        bmi     fcmp_neg
        ldd     2,x             ; unsigned low words as signed
        eora    #$80
        std     0,y
        ldd     6,y
        eora    #$80
        cpd     0,y
        bra     fcmp_exit
fcmp_neg:
        ldd     2,x             ; and reversed
        eora    #$7F
        eorb    #$FF
        std     0,y
        ldd     6,y
        eora    #$7F
        eorb    #$FF
        cpd     0,y
fcmp_exit:
        ais     #2
        pulm    d,e,y
        rts
fcmp_key:
        bita    #$7F
        bne     fcmp_key_nz
        bitb    #$80
        bne     fcmp_key_nz
        clrd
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
        tstd
        beq     flti_zero
        bpl     flti_pos
        negd
        ldx     #$8000+141*$80
flti_pos:
        tsta
        bne     flti_bits
        xgab
        aix     #-8*$80
flti_bits:
        tsta
        bmi     flti_pack
flti_loop:
        aix     #-$80
        asld
        bpl     flti_loop
flti_pack:
        tde
        ldd     #$100
        emul                    ; E=0:the high byte, D=the low byte:0
        xgdx
        ade                     ; the hidden bit adds 1 to the exponent
        xgdx
        rts
flti_zero:
        clre
        rts

;;; A=float(E:D)
ffp_fltl:
        ldx     #157*$80        ; sign and exponent-1 of E:D*2^-32
        tste
        bpl     fltl_pos
        come
        comd
        addd    #1
        adce    #0
        ldx     #$8000+157*$80
fltl_pos:
        tste
        bne     fltl_bits
        tstd
        beq     fltl_exit       ; +0
        tde
        clrd
        aix     #-16*$80
fltl_bits:
        tste
        bmi     fltl_pack
fltl_loop:
        aix     #-$80
        asld
        role
        bpl     fltl_loop
fltl_pack:
        pshm    d,e
        tsy
        ldab    0,y
        clra
        adx                     ; the hidden bit adds 1 to the exponent
        xgdx
        tde
        ldd     1,y             ; the next two bytes
        ais     #4
fltl_exit:
        rts

;;; D=int(A), truncated toward zero, clamped
ffp_fixi:
        pshm    d,e
        tsy
        ted
        asld                    ; A=exponent
        cmpa    #127
        blo     fixi_zero       ; |A|<1
        cmpa    #142
        bhs     fixi_clamp
        nega
        adda    #142
        tab
        clra
        xgdx                    ; X=1 to 15 places right
        ldd     1,y
        oraa    #$80            ; the high 16 bits of the mantissa
fixi_loop:
        lsrd
        aix     #-1
        bne     fixi_loop
        tst     0,y
        bpl     fixi_exit
        negd
fixi_exit:
        ais     #4
        rts
fixi_zero:
        clrd
        ais     #4
        rts
fixi_clamp:
        ldd     #$7FFF
        tst     0,y
        bpl     fixi_exit
        ldd     #$8000
        ais     #4
        rts

;;; E:D=int(A), truncated toward zero, clamped
ffp_fixl:
        pshm    d,e
        tsy
        ted
        asld                    ; A=exponent
        cmpa    #127
        blo     fixl_zero       ; |A|<1
        cmpa    #158
        bhs     fixl_clamp
        nega
        adda    #158
        tab
        clra
        xgdx                    ; X=1 to 31 places right
        lde     1,y
        ore     #$8000
        ldaa    3,y
        clrb                    ; E:D=the mantissa*2^8
fixl_loop:
        lsre
        rord
        aix     #-1
        bne     fixl_loop
        tst     0,y
        bpl     fixl_exit
        come
        comd
        addd    #1
        adce    #0
fixl_exit:
        ais     #4
        rts
fixl_zero:
        clre
        clrd
        ais     #4
        rts
fixl_clamp:
        lde     #$7FFF
        ldd     #$FFFF
        tst     0,y
        bpl     fixl_exit
        lde     #$8000
        clrd
        ais     #4
        rts
