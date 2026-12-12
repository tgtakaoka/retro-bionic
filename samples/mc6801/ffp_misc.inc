;;; -*- mode: asm; mode: flyspell-prog; -*-

;;; FDIV, FCMP, FLTI, FLTL, FIXI and FIXL of our own fast floating point
;;; (ffp.inc), with its working storage.

;;; FDIV's exits, before it to be in reach
fdiv_zero:
        clra
        clrb
        std     FPA
        std     FPA+2
        rts
fdiv_clamp:
        ldaa    SG
        oraa    #$7F
        ldab    #$7F
        std     FPA
        ldd     #$FFFF
        std     FPA+2
        rts

;;; FPA=FPA/B; B=0 clamps, then A=0 gives 0
;;; Restoring division of the 24-bit mantissas, one quotient bit a step,
;;; the quotient in MB.
ffp_fdiv:
        ldaa    0,x
        eora    FPA
        anda    #$80
        staa    SG              ; result sign
        ldd     0,x
        asld                    ; A=B's exponent
        tsta
        beq     fdiv_clamp      ; B=0
        staa    EA
        lsrb
        orab    #$80
        stab    B2
        ldd     2,x
        std     B1              ; B's mantissa
        ldd     FPA
        asld                    ; A=A's exponent
        tsta
        beq     fdiv_zero       ; A=0
        tab
        clra
        subb    EA
        sbca    #0
        addd    #127
        std     EW              ; exponent difference+127
        clr     PR
        ldab    FPA+1
        orab    #$80
        stab    PR+1
        ldd     FPA+2
        std     PR+2            ; A's mantissa
        ldaa    PR+1
        cmpa    B2
        bne     fdiv_order
        ldd     PR+2
        subd    B1
fdiv_order:
        bhs     fdiv_start      ; B's mantissa<=A's
        asl     PR+3
        rol     PR+2
        rol     PR+1
        rol     PR
        ldd     EW
        subd    #1
        std     EW
fdiv_start:
        ldaa    #24
        staa    EA
fdiv_loop:
        ldd     PR+2
        subd    B1
        std     TMP
        ldaa    PR+1
        sbca    B2
        ldab    PR
        sbcb    #0
        bcs     fdiv_shift      ; C=1: no quotient bit
        stab    PR
        staa    PR+1
        ldd     TMP
        std     PR+2
fdiv_shift:                     ; quotient bit=NOT C
        rol     MB+2
        rol     MB+1
        rol     MB
        asl     PR+3
        rol     PR+2
        rol     PR+1
        rol     PR
        dec     EA
        bne     fdiv_loop
        com     MB
        com     MB+1
        com     MB+2
        ldd     EW
        ble     fdiv_underflow  ; exponent<=0
        subd    #255
        bge     fdiv_overflow   ; exponent>=FF
        ldd     MB+1
        std     FPA+2
        ldab    MB
        aslb                    ; the hidden bit out
        ldaa    EW+1
        lsra
        rorb                    ; exponent bit 0
        oraa    SG
        std     FPA
        rts
fdiv_underflow:
        jmp     fdiv_zero
fdiv_overflow:
        jmp     fdiv_clamp

;;; Compare FPA with B, the flags set as by SUBD of signed integers:
;;; any float of exponent 0 is zero. D and X are kept.
ffp_fcmp:
        psha
        pshb
        ldd     0,x
        bsr     fcmp_key
        std     TMP             ; B's high word as a signed key
        ldd     FPA
        bsr     fcmp_key        ; A's
        subd    TMP
        bne     fcmp_exit
        ldd     TMP
        beq     fcmp_exit       ; both zero
        bmi     fcmp_neg
        ldd     2,x             ; unsigned low words as signed
        eora    #$80
        std     TMP
        ldd     FPA+2
        eora    #$80
        subd    TMP
        bra     fcmp_exit
fcmp_neg:
        ldd     2,x             ; and reversed
        eora    #$7F
        eorb    #$FF
        std     TMP
        ldd     FPA+2
        eora    #$7F
        eorb    #$FF
        subd    TMP
fcmp_exit:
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

;;; FPA=float(D)
ffp_flti:
        clr     SG
        subd    #0
        beq     flti_zero
        bpl     flti_pos
        coma
        comb
        addd    #1
        psha
        ldaa    #$80
        staa    SG
        pula
flti_pos:
        psha
        ldaa    #142            ; the exponent of D*2^-16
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
        asld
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
        std     FPA
        rts
flti_zero:
        std     FPA
        std     FPA+2
        rts

;;; FPA=float(D:X)
ffp_fltl:
        std     PR
        stx     PR+2
        clr     SG
        tsta
        bpl     fltl_pos
        ldaa    #$80
        staa    SG
        ldd     #0
        subd    PR+2
        std     PR+2
        ldd     #0
        sbcb    PR+1
        sbca    PR
        std     PR
fltl_pos:
        ldaa    #158            ; the exponent of D:X*2^-32
        staa    EXP
        ldd     PR
        bne     fltl_byte
        ldd     PR+2
        beq     flti_zero       ; +0
        std     PR
        clr     PR+2
        clr     PR+3
        ldaa    #158-16
        staa    EXP
fltl_byte:
        ldaa    PR
        bne     fltl_bits
        ldd     PR+1
        std     PR
        ldaa    PR+3
        staa    PR+2
        clr     PR+3
        ldaa    EXP
        suba    #8
        staa    EXP
fltl_bits:
        ldd     PR
        bmi     fltl_pack
fltl_loop:
        dec     EXP
        asl     PR+3
        rol     PR+2
        rolb
        rola
        bpl     fltl_loop
        std     PR
fltl_pack:
        ldd     PR+1
        std     FPA+2
        ldab    PR
        aslb                    ; the hidden bit out
        ldaa    EXP
        lsra
        rorb                    ; exponent bit 0
        oraa    SG
        std     FPA
        rts

;;; D=int(FPA), truncated toward zero, clamped
ffp_fixi:
        ldd     FPA
        asld                    ; A=exponent
        cmpa    #127
        blo     fixi_zero       ; |A|<1
        cmpa    #142
        bhs     fixi_clamp
        nega
        adda    #142
        staa    EXP             ; 1 to 15 places right
        ldaa    FPA+1
        oraa    #$80
        ldab    FPA+2           ; the high 16 bits of the mantissa
fixi_loop:
        lsrd
        dec     EXP
        bne     fixi_loop
        tst     FPA
        bpl     fixi_exit
        coma
        comb
        addd    #1
fixi_exit:
        rts
fixi_zero:
        clra
        clrb
        rts
fixi_clamp:
        tst     FPA
        bmi     fixi_min
        ldd     #$7FFF
        rts
fixi_min:
        ldd     #$8000
        rts

;;; D:X=int(FPA), truncated toward zero, clamped
ffp_fixl:
        ldd     FPA
        asld                    ; A=exponent
        cmpa    #127
        blo     fixl_zero       ; |A|<1
        cmpa    #158
        bhs     fixl_clamp
        nega
        adda    #158
        staa    EXP             ; 1 to 31 places right
        ldaa    FPA+1
        oraa    #$80
        staa    PR
        ldd     FPA+2
        std     PR+1
        clr     PR+3            ; the mantissa*2^8
fixl_bytes:
        ldaa    EXP
        cmpa    #8
        blo     fixl_bits
        suba    #8
        staa    EXP
        ldd     PR+1
        std     PR+2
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
        dec     EXP
        bne     fixl_loop
fixl_sign:
        ldd     PR
        ldx     PR+2
        tst     FPA
        bpl     fixl_exit
        ldd     #0
        subd    PR+2
        std     PR+2
        ldd     #0
        sbcb    PR+1
        sbca    PR
        ldx     PR+2
fixl_exit:
        rts
fixl_zero:
        clra
        clrb
        ldx     #0
        rts
fixl_clamp:
        tst     FPA
        bmi     fixl_min
        ldd     #$7FFF
        ldx     #$FFFF
        rts
fixl_min:
        ldd     #$8000
        ldx     #0
        rts
