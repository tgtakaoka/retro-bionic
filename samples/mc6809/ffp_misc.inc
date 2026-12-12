;;; -*- mode: asm; mode: flyspell-prog; -*-

;;; FDIV, FCMP, FLTI, FLTL, FIXI and FIXL of our own fast floating point
;;; (ffp.inc), MC6809 code the HD6309 build shares.

;;; FDIV's exits, before it to be in reach
fdiv_zero:
        clra
        clrb
        tfr     d,x
        leas    FD_A+4,s
        rts
fdiv_clamp:
        lda     FD_SG,s
        ora     #$7F
        ldb     #$7F
        ldx     #$FFFF
        leas    FD_A+4,s
        rts

;;; A=A/B; B=0 clamps, then A=0 gives 0
;;; Restoring division of the 24-bit mantissas, one quotient bit a step.
FD_R:   equ     0               ; remainder, 4 bytes
FD_Q:   equ     4               ; quotient, 3 bytes
FD_N:   equ     7               ; steps left
FD_E:   equ     8               ; result exponent, 2 bytes
FD_SG:  equ     10              ; result sign, bit 7
FD_A:   equ     11              ; A
ffp_fdiv:
        pshs    x,d
        leas    -FD_A,s
        eora    ,y
        anda    #$80
        sta     FD_SG,s
        ldb     1,y
        lslb
        ldb     ,y
        rolb                    ; B's exponent
        beq     fdiv_clamp      ; B=0
        stb     FD_N,s
        lda     FD_A+1,s
        lsla
        lda     FD_A,s
        rola                    ; A's exponent
        beq     fdiv_zero       ; A=0
        tfr     a,b
        clra
        subb    FD_N,s
        sbca    #0
        addd    #127
        std     FD_E,s          ; exponent difference+127
        clr     FD_R,s
        ldd     FD_A+1,s
        ora     #$80
        std     FD_R+1,s
        lda     FD_A+3,s
        sta     FD_R+3,s        ; A's mantissa
        ldb     1,y
        orb     #$80
        cmpb    FD_R+1,s
        bne     fdiv_order
        ldd     2,y
        cmpd    FD_R+2,s
fdiv_order:
        bls     fdiv_start      ; B's mantissa<=A's
        lsl     FD_R+3,s
        rol     FD_R+2,s
        rol     FD_R+1,s
        rol     FD_R,s
        ldd     FD_E,s
        subd    #1
        std     FD_E,s
fdiv_start:
        lda     #24
        sta     FD_N,s
fdiv_loop:
        ldd     FD_R+2,s
        subd    2,y
        tfr     d,u
        lda     1,y
        ora     #$80
        sta     FD_SG+1,s       ; A's top byte, no longer needed, as
        lda     FD_R+1,s        ; scratch
        sbca    FD_SG+1,s
        ldb     FD_R,s
        sbcb    #0
        bcs     fdiv_shift      ; C=1: no quotient bit
        stu     FD_R+2,s
        sta     FD_R+1,s
        stb     FD_R,s
fdiv_shift:                     ; quotient bit=NOT C
        rol     FD_Q+2,s
        rol     FD_Q+1,s
        rol     FD_Q,s
        lsl     FD_R+3,s
        rol     FD_R+2,s
        rol     FD_R+1,s
        rol     FD_R,s
        dec     FD_N,s
        bne     fdiv_loop
        com     FD_Q,s
        com     FD_Q+1,s
        com     FD_Q+2,s
        ldd     FD_E,s
        cmpd    #0
        lble    fdiv_zero       ; exponent<=0
        cmpd    #255
        lbge    fdiv_clamp      ; exponent>=FF
        lda     FD_Q,s
        lsla                    ; drop the hidden bit
        lsrb
        rora
        orb     FD_SG,s
        exg     a,b
        ldx     FD_Q+1,s
        leas    FD_A+4,s
        rts

;;; Compare A with B, the flags set as by CMPD of signed integers: any
;;; float of exponent 0 is zero.
ffp_fcmp:
        pshs    u,x,d
        ldd     ,y
        bsr     fcmp_key
        tfr     d,u             ; B's high word as a signed key
        ldd     ,s
        bsr     fcmp_key        ; A's
        pshs    u
        cmpd    ,s++
        bne     fcmp_exit
        cmpd    #0
        beq     fcmp_exit       ; both zero
        bmi     fcmp_neg
        ldd     2,y             ; unsigned low words as signed
        eora    #$80
        pshs    d
        ldd     4,s
        eora    #$80
        cmpd    ,s++
        puls    d,x,u,pc
fcmp_neg:
        ldd     2,y             ; and reversed
        eora    #$7F
        eorb    #$FF
        pshs    d
        ldd     4,s
        eora    #$7F
        eorb    #$FF
        cmpd    ,s++
fcmp_exit:
        puls    d,x,u,pc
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
        cmpd    #0
        beq     flti_zero
        bpl     flti_pos
        nega
        negb
        sbca    #0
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
        lslb
        rola
        bpl     flti_loop
flti_pack:
        pshs    x,b             ; the low byte
        tfr     a,b
        clra
        addd    1,s             ; the hidden bit adds 1 to the exponent
        ldx     #0
        stx     1,s
        ldx     ,s              ; low byte:0
        leas    3,s
        rts
flti_zero:
        tfr     d,x
        rts

;;; A=float(D:X)
ffp_fltl:
        pshs    x,d
        ldu     #157*$80        ; sign and exponent-1 of D:X*2^-32
        tsta
        bpl     fltl_pos
        ldd     #0
        subd    2,s
        std     2,s
        ldd     #0
        sbcb    1,s
        sbca    ,s
        std     ,s
        ldu     #$8000+157*$80
fltl_pos:
        ldd     ,s
        bne     fltl_byte
        ldd     2,s
        beq     fltl_exit       ; +0
        std     ,s
        clr     2,s
        clr     3,s
        leau    -16*$80,u
fltl_byte:
        lda     ,s
        bne     fltl_bits
        ldd     1,s
        std     ,s
        lda     3,s
        sta     2,s
        clr     3,s
        leau    -8*$80,u
fltl_bits:
        lda     ,s
        bmi     fltl_pack
fltl_loop:
        leau    -$80,u
        lsl     3,s
        rol     2,s
        rol     1,s
        rol     ,s
        bpl     fltl_loop
fltl_pack:
        ldx     1,s             ; the next two bytes
        ldb     ,s
        clra
        pshs    u
        addd    ,s++            ; the hidden bit adds 1 to the exponent
fltl_exit:
        leas    4,s
        rts

;;; D=int(A), truncated toward zero, clamped
ffp_fixi:
        pshs    x,d
        lslb
        rola                    ; A=exponent
        cmpa    #127
        blo     fixi_zero       ; |A|<1
        cmpa    #142
        bhs     fixi_clamp
        nega
        adda    #142
        sta     3,s             ; 1 to 15 places right
        ldd     1,s
        ora     #$80            ; the high 16 bits of the mantissa
fixi_loop:
        lsra
        rorb
        dec     3,s
        bne     fixi_loop
        tst     ,s
        bpl     fixi_exit
        nega
        negb
        sbca    #0
fixi_exit:
        leas    4,s
        rts
fixi_zero:
        ldd     #0
        leas    4,s
        rts
fixi_clamp:
        ldd     #$7FFF
        tst     ,s
        bpl     fixi_exit
        ldd     #$8000
        leas    4,s
        rts

;;; D:X=int(A), truncated toward zero, clamped
ffp_fixl:
        pshs    x,d
        lslb
        rola                    ; A=exponent
        cmpa    #127
        blo     fixl_zero       ; |A|<1
        cmpa    #158
        bhs     fixl_clamp
        nega
        adda    #158            ; 1 to 31 places right
        ldb     ,s
        pshs    d               ; the count and the sign
        ldd     3,s
        ora     #$80
        std     2,s
        ldb     5,s
        stb     4,s
        clr     5,s             ; the mantissa*2^8
fixl_bytes:
        lda     ,s
        cmpa    #8
        blo     fixl_bits
        suba    #8
        sta     ,s
        ldd     3,s
        std     4,s
        ldb     2,s
        stb     3,s
        clr     2,s
        bra     fixl_bytes
fixl_bits:
        tsta
        beq     fixl_sign
fixl_loop:
        lsr     2,s
        ror     3,s
        ror     4,s
        ror     5,s
        dec     ,s
        bne     fixl_loop
fixl_sign:
        ldd     2,s
        ldx     4,s
        tst     1,s
        bpl     fixl_exit
        ldd     #0
        subd    4,s
        tfr     d,x
        ldd     #0
        sbcb    3,s
        sbca    2,s
fixl_exit:
        leas    6,s
        rts
fixl_zero:
        ldd     #0
        tfr     d,x
        leas    4,s
        rts
fixl_clamp:
        ldd     #$7FFF
        ldx     #$FFFF
        tst     ,s
        bpl     fixl_clamp_exit
        ldd     #$8000
        ldx     #0
fixl_clamp_exit:
        leas    4,s
        rts
