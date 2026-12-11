;;; -*- mode: asm; mode: flyspell-prog; -*-
;;; HC11FP, the MC68HC11 floating-point package of Motorola application
;;; note AN974 by Gordon Doughman, 1986, ported to the MC6809 from
;;; ../mc68hc11/hc11fp.inc. Its notice, kept below, reads: "The source
;;; code for this floating point package for the MC68HC11 may be freely
;;; distributed under the rules of public domain. However it is a
;;; copyrighted work and as such may not be sold as a product or be
;;; included as part of a product for sale without the express
;;; permission of the author. Any object code produced by the source
;;; code may be included as part of a product for sale."
;;;
;;; Each M68HC11 instruction becomes its MC6809 equivalent: LDAA as LDA,
;;; PSHX as PSHS X, INX as LEAX 1,X, TSX as TFR S,X, XGDX as EXG D,X,
;;; LSLD as LSLB and ROLA, ABA as PSHS B and ADDA ,S+. The 6809's S
;;; points at the last byte pushed, where the M68HC11's TSX points, so
;;; every stack offset stays. The accumulators FPACC1EX to MANTSGN2 are
;;; offsets the includer defines in a frame U points to, so the package
;;; keeps no data of its own; LDX #FPACC1EX becomes LEAX FPACC1EX,U.
;;; FLTASC divides by 10 in a loop, the 6809 having no IDIV, and
;;; GETFPACx and PUTFPACx clear C after their TST as the M68HC11's does.
;;; PULFPAC2 keeps the C and A of the routine returning through it
;;; instead of those of its GETFPAC2, so FLTADD, FLTSUB, FLTMUL, FLTDIV
;;; and FLTSQR report their errors, FLTMUL returns a zero operand's zero
;;; product without the overflow error the original flags for it, and
;;; FLTADD compares the exponents unsigned (BCC for BPL), so operands
;;; 2^128 and more apart no longer return the smaller one, and FLTDIV
;;; sets C with its underflow error.

;******************************************************************************
;                                  HC11FP                                     *
;                                                                             *
;                              Copyright 1986                                 *
;                                    by                                       *
;                              Gordon Doughman                                *
;                                                                             *
;       The source code for this floating point package for the MC68HC11      *
;       may be freely distributed under the rules of public domain. However   *
;       it is a copyrighted work and as such may not be sold as a product     *
;       or be included as part of a product for sale without the express      *
;       permission of the author. Any object code produced by the source      *
;       code may be included as part of a product for sale.                   *
;                                                                             *
;       If there are any questions or comments about the floating point       *
;       package please feel free to contact me.                               *
;                                                                             *
;                              Gordon Doughman                                *
;                              Motorola Semiconductor                         *
;                              3490 South Dixie Drive                         *
;                              Dayton, OH  45439                              *
;                              (513) 294-2231                                 *
;                                                                             *
;******************************************************************************
;
;
;
;         ORG    $0000
;
;FPACC1EX RMB    1            FLOATING POINT ACCUMULATOR #1..
;FPACC1MN RMB    3
;MANTSGN1 RMB    1            MANTISSA SIGN FOR FPACC1 (0=+, FF=-).
;FPACC2EX RMB    1            FLOATING POINT ACCUMULATOR #2.
;FPACC2MN RMB    3
;MANTSGN2 RMB    1            MANTISSA SIGN FOR FPACC2 (0=+, FF=-).
;
;
FLTFMTER: equ   1                ; floating point format error in ASCFLT
OVFERR: equ     2                ; floating point overflow error
UNFERR: equ     3                ; floating point underflow error
DIV0ERR: equ    4                ; division by 0 error
TOLGSMER: equ   5                ; number too large or small to convert to int.
NSQRTERR: equ   6                ; tried to take the square root of negative #
TAN90ERR: equ   7                ; TANgent of 90 degrees attempted
;
;
;         TTL    ASCFLT
;*****************************************************************************
;                                                                            *
;                        ASCII TO FLOATING POINT ROUTINE                     *
;                                                                            *
;       This routine will accept most any ASCII floating point format        *
;       and return a 32-bit floating point number.  The following are        *
;       some examples of legal ASCII floating point numbers.                 *
;                                                                            *
;       20.095                                                               *
;       0.125                                                                *
;       7.2984E10                                                            *
;       167.824E5                                                            *
;       5.9357E-7                                                            *
;       500                                                                  *
;                                                                            *
;       The floating point number returned is in "FPACC1".                   *
;                                                                            *
;                                                                            *
;       The exponent is biased by 128 to facilitate floating point           *
;       comparisons.  A pointer to the ASCII string is passed to the         *
;       routine in the D-register.                                           *
;                                                                            *
;                                                                            *
;*****************************************************************************
;
;
;        ORG    $0000
;
;        FPACC1EX RMB    1            FLOATING POINT ACCUMULATOR #1..
;        FPACC1MN RMB    3
;        MANTSGN1 RMB    1            MANTISSA SIGN FOR FPACC1 (0=+, FF=-).
;        FPACC2EX RMB    1            FLOATING POINT ACCUMULATOR #2.
;        FPACC2MN RMB    3
;        MANTSGN2 RMB    1            MANTISSA SIGN FOR FPACC2 (0=+, FF=-).
;
;
;        FLTFMTER EQU    1
;
;
;        LOCAL VARIABLES (ON STACK POINTED TO BY Y)
;
EXPSIGN: equ    0                ; EXPONENT SIGN (0=+, FF=-).
PWR10EXP: equ   1                ; POWER 10 EXPONENT.
;
;
;         ORG    $C000        (TEST FOR EVB)
;
ASCFLT: equ     *
        pshs    x                ; SAVE POINTER TO ASCII STRING.
        jsr     PSHFPAC2         ; SAVE FPACC2.
        ldx     #0               ; PUSH ZEROS ON STACK TO INITIALIZE LOCALS.
        pshs    x                ; ALLOCATE 2 BYTES FOR LOCALS.
        stx     FPACC1EX,u       ; CLEAR FPACC1.
        stx     FPACC1EX+2,u
        clr     MANTSGN1,u       ; MAKE THE MANTISSA SIGN POSITIVE INITIALLY.
        tfr     s,y              ; POINT TO LOCALS.
        ldx     6,y              ; GET POINTER TO ASCII STRING.
ASCFLT1: lda     0,x             ; GET 1ST CHARACTER IN STRING.
        jsr     NUMERIC          ; IS IT A NUMBER.
        bcs     ASCFLT4          ; YES. GO PROCESS IT.
;
;        LEADING MINUS SIGN ENCOUNTERED?
;
ASCFLT2: cmpa    #'-'            ; NO. IS IT A MINUS SIGN?
        bne     ASCFLT3          ; NO. GO CHECK FOR DECIMAL POINT.
        com     MANTSGN1,u       ; YES. SET MANTISSA SIGN. LEADING MINUS BEFORE?
        leax    1,x              ; POINT TO NEXT CHARACTER.
        lda     0,x              ; GET IT.
        jsr     NUMERIC          ; IS IT A NUMBER?
        bcs     ASCFLT4          ; YES. GO PROCESS IT.
;
;        LEADING DECIMAL POINT?
;

ASCFLT3: cmpa    #'.'            ; IS IT A DECIMAL POINT?
        bne     ASCFLT5          ; NO. FORMAT ERROR.
        leax    1,x              ; YES. POINT TO NEXT CHARACTER.
        lda     0,x              ; GET IT.
        jsr     NUMERIC          ; MUST HAVE AT LEAST ONE DIGIT AFTER D.P.
        bcc     ASCFLT5          ; GO REPORT ERROR.
        jmp     ASCFLT11         ; GO BUILD FRACTION.
;
;        FLOATING POINT FORMAT ERROR
;
ASCFLT5: leas    1,s             ; DE-ALLOCATE LOCALS.
        leas    1,s
        jsr     PULFPAC2         ; RESTORE FPACC2.
        puls    x                ; GET POINTER TO TERMINATING CHARACTER IN STRING.
        lda     #FLTFMTER        ; FORMAT ERROR.
        orcc    #1               ; SET ERROR FLAG.
        rts                      ; RETURN.
;
;        PRE DECIMAL POINT MANTISSA BUILD
;
ASCFLT4: lda     0,x
        jsr     NUMERIC
        bcc     ASCFLT10
        jsr     ADDNXTD
        leax    1,x
        bcc     ASCFLT4
;
;        PRE DECIMAL POINT MANTISSA OVERFLOW
;
ASCFLT6: inc     FPACC1EX,u      ; INC FOR EACH DIGIT ENCOUNTERED PRIOR TO D.P.
        lda     0,x              ; GET NEXT CHARACTER.
        leax    1,x              ; POINT TO NEXT.
        jsr     NUMERIC          ; IS IT S DIGIT?
        bcs     ASCFLT6          ; YES. KEEP BUILDING POWER 10 MANTISSA.
        cmpa    #'.'             ; NO. IS IT A DECIMAL POINT?
        bne     ASCFLT7          ; NO. GO CHECK FOR THE EXPONENT.
;
;        ANY FRACTIONAL DIGITS ARE NOT SIGNIFIGANT
;
ASCFLT8: lda     0,x             ; GET THE NEXT CHARACTER.
        jsr     NUMERIC          ; IS IT A DIGIT?
        bcc     ASCFLT7          ; NO. GO CHECK FOR AN EXPONENT.
        leax    1,x              ; POINT TO THE NEXT CHARACTER.
        bra     ASCFLT8          ; FLUSH REMAINING DIGITS.
ASCFLT7: cmpa    #'E'            ; NO. IS IT THE EXPONENT?
        beq     ASCFLT13         ; YES. GO PROCESS IT.
        jmp     FINISH           ; NO. GO FINISH THE CONVERSION.
;
;        PROCESS THE EXPONENT
;
ASCFLT13: leax    1,x            ; POINT TO NEXT CHARACTER.
        lda     0,x              ; GET THE NEXT CHARACTER.
        jsr     NUMERIC          ; SEE IF IT'S A DIGIT.
        bcs     ASCFLT9          ; YES. GET THE EXPONENT.
        cmpa    #'-'             ; NO. IS IT A MINUS SIGN?
        beq     ASCFLT15         ; YES. GO FLAG A NEGATIVE EXPONENT.
        cmpa    #'+'             ; NO. IS IT A PLUS SIGN?
        beq     ASCFLT16         ; YES. JUST IGNORE IT.
        bra     ASCFLT5          ; NO. FORMAT ERROR.
ASCFLT15: com     EXPSIGN,y      ; FLAG A NEGATIVE EXPONENT. IS IT 1ST?
ASCFLT16: leax    1,x            ; POINT TO NEXT CHARACTER.
        lda     0,x              ; GET NEXT CHARACTER.
        jsr     NUMERIC          ; IS IT A NUMBER?
        bcc     ASCFLT5          ; NO. FORMAT ERROR.
ASCFLT9: suba    #$30            ; MAKE IT BINARY.
        sta     PWR10EXP,y       ; BUILD THE POWER 10 EXPONENT.
        leax    1,x              ; POINT TO NEXT CHARACTER.
        lda     0,x              ; GET IT.
        jsr     NUMERIC          ; IS IT NUMERIC?
        bcc     ASCFLT14         ; NO. GO FINISH UP THE CONVERSION.
        ldb     PWR10EXP,y       ; YES. GET PREVIOUS DIGIT.
        lslb                     ; MULT. BY 2.
        lslb                     ; NOW BY 4.
        addb    PWR10EXP,y       ; BY 5.
        lslb                     ; BY 10.
        suba    #$30             ; MAKE SECOND DIGIT BINARY.
        pshs    b                ; ADD IT TO FIRST DIGIT.
        adda    ,s+
        sta     PWR10EXP,y
        cmpa    #38              ; IS THE EXPONENT OUT OF RANGE?
        bhi     ASCFLT5          ; YES. REPORT ERROR.
ASCFLT14: lda     PWR10EXP,y     ; GET POWER 10 EXPONENT.
        tst     EXPSIGN,y        ; WAS IT NEGATIVE?
        bpl     ASCFLT12         ; NO. GO ADD IT TO BUILT 10 PWR EXPONENT.
        nega
ASCFLT12: adda    FPACC1EX,u     ; FINAL TOTAL PWR 10 EXPONENT.
        sta     FPACC1EX,u       ; SAVE RESULT.
        bra     FINISH           ; GO FINISH UP CONVERSION.
;
;        PRE-DECIMAL POINT NON-DIGIT FOUND, IS IT A DECIMAL POINT?
;
ASCFLT10: cmpa    #'.'           ; IS IT A DECIMAL POINT?
        bne     ASCFLT7          ; NO. GO CHECK FOR THE EXPONENT.
        leax    1,x              ; YES. POINT TO NEXT CHARACTER.
;
;        POST DECIMAL POINT PROCESSING
;
ASCFLT11: lda     0,x            ; GET NEXT CHARACTER.
        jsr     NUMERIC          ; IS IT NUMERIC?
        bcc     ASCFLT7          ; NO. GO CHECK FOR EXPONENT.
        bsr     ADDNXTD          ; YES. ADD IN THE DIGIT.
        leax    1,x              ; POINT TO THE NEXT CHARACTER.
        bcs     ASCFLT8          ; IF OVER FLOW, FLUSH REMAINING DIGITS.
        dec     FPACC1EX,u       ; ADJUST THE 10 POWER EXPONENT.
        bra     ASCFLT11         ; PROCESS ALL FRACTIONAL DIGITS.
;
;
;
ADDNXTD: lda     FPACC1MN,u      ; GET UPPER 8 BITS.
        sta     FPACC2MN,u       ; COPY INTO FPAC2.
        ldd     FPACC1MN+1,u     ; GET LOWER 16 BITS OF MANTISSA.
        std     FPACC2MN+1,u     ; COPY INTO FPACC2.
        lslb                     ; MULT. BY 2.
        rola
        rol     FPACC1MN,u       ; OVERFLOW?
        bcs     ADDNXTD1         ; YES. DON'T ADD THE DIGIT IN.
        lslb                     ; MULT BY 4.
        rola
        rol     FPACC1MN,u       ; OVERFLOW?
        bcs     ADDNXTD1         ; YES. DON'T ADD THE DIGIT IN.
        addd    FPACC2MN+1,u     ; BY 5.
        pshs    a                ; SAVE A.
        lda     FPACC1MN,u       ; GET UPPER 8 BITS.
        adca    #0               ; ADDIN POSSABLE CARRY FROM LOWER 16 BITS.
        adda    FPACC2MN,u       ; ADD IN UPPER 8 BITS.
        sta     FPACC1MN,u       ; SAVE IT.
        puls    a                ; RESTORE A.
        bcs     ADDNXTD1         ; OVERFLOW? IF SO DON'T ADD IT IN.
        lslb                     ; BY 10.
        rola
        rol     FPACC1MN,u
        std     FPACC1MN+1,u     ; SAVE THE LOWER 16 BITS.
        bcs     ADDNXTD1         ; OVERFLOW? IF SO DON'T ADD IT IN.
        ldb     0,x              ; GET CURRENT DIGIT.
        subb    #$30             ; MAKE IT BINARY.
        clra                     ; 16-BIT.
        addd    FPACC1MN+1,u     ; ADD IT IN TO TOTAL.
        std     FPACC1MN+1,u     ; SAVE THE RESULT.
        lda     FPACC1MN,u       ; GET UPPER 8 BITS.
        adca    #0               ; ADD IN POSSIBLE CARRY. OVERFLOW?
        bcs     ADDNXTD1         ; YES. COPY OLD MANTISSA FROM FPACC2.
        sta     FPACC1MN,u       ; NO. EVERYHING OK.
        rts                      ; RETURN.
ADDNXTD1: ldd     FPACC2MN+1,u   ; RESTORE THE ORIGINAL MANTISSA BECAUSE
        std     FPACC1MN+1,u     ; OF OVERFLOW.
        lda     FPACC2MN,u
        sta     FPACC1MN,u
        rts                      ; RETURN.
;
;
;
;        NOW FINISH UP CONVERSION BY MULTIPLYING THE RESULTANT MANTISSA
;        BY 10 FOR EACH POSITIVE POWER OF 10 EXPONENT RECIEVED OR BY .1
;        (DIVIDE BY 10) FOR EACH NEGATIVE POWER OF 10 EXPONENT RECIEVED.
;
;
FINISH: equ     *
        stx     6,y              ; SAVE POINTER TO TERMINATING CHARACTER IN STRING.
        leax    FPACC1EX,u       ; POINT TO FPACC1.
        jsr     CHCK0            ; SEE IF THE NUMBER IS ZERO.
        beq     FINISH3          ; QUIT IF IT IS.
        lda     FPACC1EX,u       ; GET THE POWER 10 EXPONENT.
        sta     PWR10EXP,y       ; SAVE IT.
        lda     #$80+24          ; SET UP INITIAL EXPONENT (# OF BITS + BIAS).
        sta     FPACC1EX,u
        jsr     FPNORM           ; GO NORMALIZE THE MANTISSA.
        tst     PWR10EXP,y       ; IS THE POWER 10 EXPONENT POSITIVE OR ZERO?
        beq     FINISH3          ; IT'S ZERO, WE'RE DONE.
        bpl     FINISH1          ; IT'S POSITIVE MULTIPLY BY 10.
        ldx     #CONSTP1         ; NO. GET CONSTANT .1 (DIVIDE BY 10).
        jsr     GETFPAC2         ; GET CONSTANT INTO FPACC2.
        neg     PWR10EXP,y       ; MAKE THE POWER 10 EXPONENT POSITIVE.
        bra     FINISH2          ; GO DO THE MULTIPLIES.
FINISH1: ldx     #CONST10        ; GET CONSTANT '10' TO MULTIPLY BY.
        jsr     GETFPAC2         ; GET CONSTANT INTO FPACC2.
FINISH2: jsr     FLTMUL          ; GO MULTIPLY FPACC1 BY FPACC2, RESULT IN FPACC1.
        dec     PWR10EXP,y       ; DECREMENT THE POWER 10 EXPONENT.
        bne     FINISH2          ; GO CHECK TO SEE IF WE'RE DONE.
FINISH3: leas    1,s             ; DE-ALLOCATE LOCALS.
        leas    1,s
        jsr     PULFPAC2         ; RESTORE FPACC2.
        puls    x                ; GET POINTER TO TERMINATING CHARACTER IN STRING.
        rts                      ; RETURN WITH NUMBER IN FPACC1.
;
;
NUMERIC: equ    *
        cmpa    #'0'             ; IS IT LESS THAN AN ASCII 0?
        blo     NUMERIC1         ; YES. NOT NUMERIC.
        cmpa    #'9'             ; IS IT GREATER THAN AN ASCII 9?
        bhi     NUMERIC1         ; YES. NOT NUMERIC.
        orcc    #1               ; IT WAS NUMERIC. SET THE CARRY.
        rts                      ; RETURN.
NUMERIC1: andcc   #$FE           ; NON-NUMERIC CHARACTER. CLEAR THE CARRY.
        rts                      ; RETURN.
;
FPNORM: equ     *
        leax    FPACC1EX,u       ; POINT TO FPACC1.
        bsr     CHCK0            ; CHECK TO SEE IF IT'S 0.
        beq     FPNORM3          ; YES. JUST RETURN.
        tst     FPACC1MN,u       ; IS THE NUMBER ALREADY NORMALIZED?
        bmi     FPNORM3          ; YES. JUST RETURN..
FPNORM1: ldd     FPACC1MN+1,u    ; GET THE LOWER 16 BITS OF THE MANTISSA.
FPNORM2: dec     FPACC1EX,u      ; DECREMENT THE EXPONENT FOR EACH SHIFT.
        beq     FPNORM4          ; EXPONENT WENT TO 0. UNDERFLOW.
        lslb                     ; SHIFT THE LOWER 16 BITS.
        rola
        rol     FPACC1MN,u       ; ROTATE THE UPPER 8 BITS. NUMBER NORMALIZED?
        bpl     FPNORM2          ; NO. KEEP SHIFTING TO THE LEFT.
        std     FPACC1MN+1,u     ; PUT THE LOWER 16 BITS BACK INTO FPACC1.
FPNORM3: andcc   #$FE            ; SHOW NO ERRORS.
        rts                      ; YES. RETURN.
FPNORM4: orcc    #1              ; FLAG ERROR.
        rts                      ; RETURN.
;
CHCK0:  equ     *                ; CHECKS FOR ZERO IN FPACC POINTED TO BY X.
        pshs    b                ; SAVE D.
        pshs    a
        ldd     0,x              ; GET FPACC EXPONENT & HIGH 8 BITS.
        bne     CHCK01           ; NOT ZERO. RETURN.
        ldd     2,x              ; CHECK LOWER 16 BITS.
CHCK01:  puls    a               ; RESTORE D.
        puls    b
        rts                      ; RETURN WITH CC SET.
;
CONSTP1: fcb    $7D,$4C,$CC,$CD  ; 0.1 DECIMAL
CONST10: fcb    $84,$20,$00,$00  ; 10.0 DECIMAL
;
;
;         TTL    FLTMUL
;*****************************************************************************
;                                                                            *
;                      FPMULT: FLOATING POINT MULTIPLY                       *
;                                                                            *
;       THIS FLOATING POINT MULTIPLY ROUTINE MULTIPLIES "FPACC1" BY          *
;       "FPACC2" AND PLACES THE RESULT IN TO FPACC1. FPACC2 REMAINS          *
;       UNCHANGED.                                                           *
;                          WORSE CASE = 2319 CYCLES = 1159 uS @ 2MHz         *
;                                                                            *
;*****************************************************************************
;
;
FLTMUL: equ     *
        jsr     PSHFPAC2         ; SAVE FPACC2.
        leax    FPACC1EX,u       ; POINT TO FPACC1
        jsr     CHCK0            ; CHECK TO SEE IF FPACC1 IS ZERO.
        beq     FPMULT7          ; IT IS. ANSWER IS 0.
        leax    FPACC2EX,u       ; POINT TO FPACC2.
        jsr     CHCK0            ; IS IT 0?
        bne     FPMULT4          ; NO. CONTINUE.
        clra                     ; CLEAR D.
        clrb
        std     FPACC1EX,u       ; MAKE FPACC1 0.
        std     FPACC1MN+1,u
        bra     FPMULT7          ; RETURN.
FPMULT4: lda     MANTSGN1,u      ; GET FPACC1 EXPONENT.
        eora    MANTSGN2,u       ; SET THE SIGN OF THE RESULT.
        sta     MANTSGN1,u       ; SAVE THE SIGN OF THE RESULT.
        lda     FPACC1EX,u       ; GET FPACC1 EXPONENT.
        adda    FPACC2EX,u       ; ADD IT TO FPACC2 EXPONENT.
        bpl     FPMULT1          ; IF RESULT IS MINUS AND
        bcc     FPMULT2          ; THE CARRY IS SET THEN:
FPMULT5: lda     #OVFERR         ; OVERFLOW ERROR.
        orcc    #1               ; SET ERROR FLAG.
        bra     FPMULT6          ; RETURN.
FPMULT1: bcs     FPMULT2         ; IF RESULT IS PLUS & THE CARRY IS SET THEN ALL OK.
        lda     #UNFERR          ; ELSE UNDERFLOW ERROR OCCURED.
        orcc    #1               ; FLAG ERROR.
        bra     FPMULT6          ; RETURN.
FPMULT2: adda    #$80            ; ADD 128 BIAS BACK IN THAT WE LOST.
        sta     FPACC1EX,u       ; SAVE THE NEW EXPONENT.
        jsr     UMULT            ; GO MULTIPLY THE "INTEGER" MANTISSAS.
FPMULT3: tst     FPACC1EX,u      ; WAS THERE AN OVERFLOW ERROR FROM ROUNDING?
        beq     FPMULT5          ; YES. RETURN ERROR.
FPMULT7: andcc  #$FE             ; SHOW NO ERRORS.
FPMULT6: jsr     PULFPAC2        ; RESTORE FPACC2.
        rts
;
;
UMULT:  equ     *
        ldx     #0
        pshs    x                ; CREATE PARTIAL PRODUCT REGISTER AND COUNTER.
        pshs    x
        tfr     s,x              ; POINT TO THE VARIABLES.
        lda     #24              ; SET COUNT TO THE NUMBER OF BITS.
        sta     0,x
UMULT1:  lda     FPACC2MN+2,u    ; GET THE L.S. BYTE OF THE MULTIPLIER.
        lsra                     ; PUT L.S. BIT IN CARRY.
        bcc     UMULT2           ; IF CARRY CLEAR, DON'T ADD MULTIPLICAND TO P.P.
        ldd     FPACC1MN+1,u     ; GET MULTIPLICAND L.S. 16 BITS.
        addd    2,x              ; ADD TO PARTIAL PRODUCT.
        std     2,x              ; SAVE IN P.P.
        lda     FPACC1MN,u       ; GET UPPER 8 BITS OF MULTIPLICAND.
        adca    1,x              ; ADD IT W/ CARRY TO P.P.
        sta     1,x              ; SAVE TO PARTIAL PRODUCT.
UMULT2:  ror     1,x             ; ROTATE PARTIAL PRODUCT TO THE RIGHT.
        ror     2,x
        ror     3,x
        ror     FPACC2MN,u       ; SHIFT THE MULTIPLIER TO THE RIGHT 1 BIT.
        ror     FPACC2MN+1,u
        ror     FPACC2MN+2,u
        dec     0,x              ; DONE YET?
        bne     UMULT1           ; NO. KEEP GOING.
        tst     1,x              ; DOES PARTIAL PRODUCT NEED TO BE NORMALIZED?
        bmi     UMULT3           ; NO. GET ANSWER & RETURN.
        lsl     FPACC2MN,u       ; GET BIT THAT WAS SHIFTED OUT OF P.P REGISTER.
        rol     3,x              ; PUT IT BACK INTO THE PARTIAL PRODUCT.
        rol     2,x
        rol     1,x
        dec     FPACC1EX,u       ; FIX EXPONENT.
UMULT3:  tst     FPACC2MN,u      ; DO WE NEED TO ROUND THE PARTIAL PRODUCT?
        bpl     UMULT4           ; NO. JUST RETURN.
        ldd     2,x              ; YES. GET THE LEAST SIGNIFIGANT 16 BITS.
        addd    #1               ; ADD 1.
        std     2,x              ; SAVE RESULT.
        lda     1,x              ; PROPIGATE THROUGH.
        adca    #0
        sta     1,x
        bcc     UMULT4           ; IF CARRY CLEAR ALL IS OK.
        ror     1,x              ; IF NOT OVERFLOW. ROTATE CARRY INTO P.P.
        ror     2,x
        ror     3,x
        inc     FPACC1EX,u       ; UP THE EXPONENT.
UMULT4:  leas    1,s             ; TAKE COUNTER OFF STACK.
        puls    x                ; GET M.S. 16 BITS OF PARTIAL PRODUCT.
        stx     FPACC1MN,u       ; PUT IT IN FPACC1.
        puls    a                ; GET L.S. 8 BITS OF PARTIAL PRODUCT.
        sta     FPACC1MN+2,u     ; PUT IT IN FPACC1.
        rts                      ; RETURN.
;
;
;
;         TTL    FLTADD
;*****************************************************************************
;                                                                            *
;                       FLOATING POINT ADDITION                              *
;                                                                            *
;       This subroutine performs floating point addition of the two numbers  *
;       in FPACC1 and FPACC2.  The result of the addition is placed in       *
;       FPACC1 while FPACC2 remains unchanged.  This subroutine performs     *
;       full signed addition so either number may be of the same or opposite *
;       sign.                                                                *
;                          WORSE CASE = 1030 CYCLES = 515 uS @ 2MHz          *
;                                                                            *
;*****************************************************************************
;
;
FLTADD: equ     *
        jsr     PSHFPAC2         ; SAVE FPACC2.
        leax    FPACC2EX,u       ; POINT TO FPACC2
        jsr     CHCK0            ; IS IT ZERO?
        bne     FLTADD1          ; NO. GO CHECK FOR 0 IN FPACC1.
FLTADD6: andcc   #$FE            ; NO ERRORS.
FLTADD10: jsr     PULFPAC2       ; RESTORE FPACC2.
        rts                      ; ANSWER IN FPACC1. RETURN.
FLTADD1: leax    FPACC1EX,u      ; POINT TO FPACC1.
        jsr     CHCK0            ; IS IT ZERO?
        bne     FLTADD2          ; NO. GO ADD THE NUMBER.
FLTADD4: ldd     FPACC2EX,u      ; ANSWER IS IN FPACC2. MOVE IT INTO FPACC1.
        std     FPACC1EX,u
        ldd     FPACC2MN+1,u     ; MOVE LOWER 16 BITS OF MANTISSA.
        std     FPACC1MN+1,u
        lda     MANTSGN2,u       ; MOVE FPACC2 MANTISSA SIGN INTO FPACC1.
        sta     MANTSGN1,u
        bra     FLTADD6          ; RETURN.
FLTADD2: lda     FPACC1EX,u      ; GET FPACC1 EXPONENT.
        cmpa    FPACC2EX,u       ; ARE THE EXPONENTS THE SAME?
        beq     FLTADD7          ; YES. GO ADD THE MANTISSA'S.
        suba    FPACC2EX,u       ; NO. FPACC1EX-FPACC2EX. IS FPACC1 > FPACC2?
        bcc     FLTADD3          ; YES. GO CHECK RANGE.
        nega                     ; NO. FPACC1 < FPACC2. MAKE DIFFERENCE POSITIVE.
        cmpa    #23              ; ARE THE NUMBERS WITHIN RANGE?
        bhi     FLTADD4          ; NO. FPACC2 IS LARGER. GO MOVE IT INTO FPACC1.
        tfr     a,b              ; PUT DIFFERENCE IN B.
        addb    FPACC1EX,u       ; CORRECT FPACC1 EXPONENT.
        stb     FPACC1EX,u       ; SAVE THE RESULT.
        leax    FPACC1MN,u       ; POINT TO FPACC1 MANTISSA.
        bra     FLTADD5          ; GO DENORMALIZE FPACC1 FOR THE ADD.
FLTADD3: cmpa    #23             ; FPACC1 > FPACC2. ARE THE NUMBERS WITHIN RANGE?
        bhi     FLTADD6          ; NO. ANSWER ALREADY IN FPACC1. JUST RETURN.
        leax    FPACC2MN,u       ; POINT TO THE MANTISSA TO DENORMALIZE.
FLTADD5: lsr     0,x             ; SHIFT THE FIRST BYTE OF THE MANTISSA.
        ror     1,x              ; THE SECOND.
        ror     2,x              ; AND THE THIRD.
        deca                     ; DONE YET?
        bne     FLTADD5          ; NO. KEEP SHIFTING.
FLTADD7: lda     MANTSGN1,u      ; GET FPACC1 MANTISSA SIGN.
        cmpa    MANTSGN2,u       ; ARE THE SIGNS THE SAME?
        beq     FLTADD11         ; YES. JUST GO ADD THE TWO MANTISSAS.
        tst     MANTSGN1,u       ; NO. IS FPACC1 THE NEGATIVE NUMBER?
        bpl     FLTADD8          ; NO. GO DO FPACC1-FPACC2.
        ldx     FPACC2MN,u       ; YES. EXCHANGE FPACC1 & FPACC2 BEFORE THE SUB.
        pshs    x                ; SAVE IT.
        ldx     FPACC1MN,u       ; GET PART OF FPACC1.
        stx     FPACC2MN,u       ; PUT IT IN FPACC2.
        puls    x                ; GET SAVED PORTION OF FPACC2
        stx     FPACC1MN,u       ; PUT IT IN FPACC1.
        ldx     FPACC2MN+2,u     ; GET LOWER 8 BITS & SIGN OF FPACC2.
        pshs    x                ; SAVE IT.
        ldx     FPACC1MN+2,u     ; GET LOWER 8 BITS & SIGN OF FPACC1.
        stx     FPACC2MN+2,u     ; PUT IT IN FPACC2.
        puls    x                ; GET SAVED PART OF FPACC2.
        stx     FPACC1MN+2,u     ; PUT IT IN FPACC1.
FLTADD8: ldd     FPACC1MN+1,u    ; GET LOWER 16 BITS OF FPACC1.
        subd    FPACC2MN+1,u     ; SUBTRACT LOWER 16 BITS OF FPACC2.
        std     FPACC1MN+1,u     ; SAVE RESULT.
        lda     FPACC1MN,u       ; GET HIGH 8 BITS OF FPACC1 MANTISSA.
        sbca    FPACC2MN,u       ; SUBTRACT HIGH 8 BITS OF FPACC2.
        sta     FPACC1MN,u       ; SAVE THE RESULT. IS THE RESULT NEGATIVE?
        bcc     FLTADD9          ; NO. GO NORMALIZE THE RESULT.
        lda     FPACC1MN,u       ; YES. NEGATE THE MANTISSA.
        coma
        pshs    a                ; SAVE THE RESULT.
        ldd     FPACC1MN+1,u     ; GET LOWER 16 BITS.
        comb                     ; FORM THE ONE'S COMPLEMENT.
        coma
        addd    #1               ; FORM THE TWO'S COMPLEMENT.
        std     FPACC1MN+1,u     ; SAVE THE RESULT.
        puls    a                ; GET UPPER 8 BITS BACK.
        adca    #0               ; ADD IN POSSIBLE CARRY.
        sta     FPACC1MN,u       ; SAVE RESULT.
        lda     #$FF             ; SHOW THAT FPACC1 IS NEGATIVE.
        sta     MANTSGN1,u
FLTADD9: jsr     FPNORM          ; GO NORMALIZE THE RESULT.
        bcc     FLTADD12         ; EVERYTHING'S OK SO RETURN.
        lda     #UNFERR          ; UNDERFLOW OCCURED DURING NORMALIZATION.
        orcc    #1               ; FLAG ERROR.
        jmp     FLTADD10         ; RETURN.
FLTADD12: jmp     FLTADD6        ; CAN'T BRANCH THAT FAR FROM HERE.
;
FLTADD11: ldd     FPACC1MN+1,u   ; GET LOWER 16 BITS OF FPACC1.
        addd    FPACC2MN+1,u     ; ADD IT TO THE LOWER 16 BITS OF FPACC2.
        std     FPACC1MN+1,u     ; SAVE RESULT IN FPACC1.
        lda     FPACC1MN,u       ; GET UPPER 8 BITS OF FPACC1.
        adca    FPACC2MN,u       ; ADD IT (WITH CARRY) TO UPPER 8 BITS OF FPACC2.
        sta     FPACC1MN,u       ; SAVE THE RESULT.
        bcc     FLTADD12         ; NO OVERFLOW SO JUST RETURN.
        ror     FPACC1MN,u       ; PUT THE CARRY INTO THE MANTISSA.
        ror     FPACC1MN+1,u     ; PROPIGATE THROUGH MANTISSA.
        ror     FPACC1MN+2,u
        inc     FPACC1EX,u       ; UP THE MANTISSA BY 1.
        bne     FLTADD12         ; EVERYTHING'S OK JUST RETURN.
        lda     #OVFERR          ; RESULT WAS TOO LARGE. OVERFLOW.
        orcc    #1               ; FLAG ERROR.
        jmp     FLTADD10         ; RETURN.
;
;
;
;         TTL    FLTSUB
;*****************************************************************************
;                                                                            *
;                     FLOATING POINT SUBTRACT SUBROUTINE                     *
;                                                                            *
;       This subroutine performs floating point subtraction ( FPACC1-FPACC2) *
;       by inverting the sign of FPACC2 and then calling FLTADD since        *
;       FLTADD performs complete signed addition.  Upon returning from       *
;       FLTADD the sign of FPACC2 is again inverted to leave it unchanged    *
;       from its original value.                                             *
;                                                                            *
;                          WORSE CASE = 1062 CYCLES = 531 uS @ 2MHz          *
;                                                                            *
;*****************************************************************************
;
;
FLTSUB: equ     *
        bsr     FLTSUB1          ; INVERT SIGN.
        jsr     FLTADD           ; GO DO FLOATING POINT ADD.
FLTSUB1: lda     MANTSGN2,u      ; GET FPACC2 MANTISSA SIGN.
        eora    #$FF             ; INVERT THE SIGN.
        sta     MANTSGN2,u       ; PUT BACK.
        rts                      ; RETURN.
;
;
;
;         TTL    FLTDIV
;*****************************************************************************
;                                                                            *
;                         FLOATING POINT DIVIDE                              *
;                                                                            *
;        This subroutine performs signed floating point divide. The          *
;        operation performed is FPACC1/FPACC2.  The divisor (FPACC2) is left *
;        unaltered and the answer is placed in FPACC1.  There are several    *
;        error conditions that can be returned by this routine.  They are:   *
;        a) division by zero.  b) overflow.  c) underflow.  As with all      *
;        other routines, an error is indicated by the carry being set and    *
;        the error code being in the A-reg.                                  *
;                                                                            *
;                          WORSE CASE = 2911 CYCLES = 1455 uS @ 2MHz         *
;                                                                            *
;*****************************************************************************
;
;
FLTDIV: equ     *
        leax    FPACC2EX,u       ; POINT TO FPACC2.
        jsr     CHCK0            ; IS THE DIVISOR 0?
        bne     FLTDIV1          ; NO. GO SEE IF THE DIVIDEND IS ZERO.
        lda     #DIV0ERR         ; YES. RETURN A DIVIDE BY ZERO ERROR.
        orcc    #1               ; FLAG ERROR.
        rts                      ; RETURN.
FLTDIV1: leax    FPACC1EX,u      ; POINT TO FPACC1.
        jsr     CHCK0            ; IS THE DIVIDEND 0?
        bne     FLTDIV2          ; NO. GO PERFORM THE DIVIDE.
        andcc   #$FE             ; YES. ANSWER IS ZERO. NO ERRORS.
        rts                      ; RETURN.
FLTDIV2: jsr     PSHFPAC2        ; SAVE FPACC2.
        lda     MANTSGN2,u       ; GET FPACC2 MANTISSA SIGN.
        eora    MANTSGN1,u       ; SET THE SIGN OF THE RESULT.
        sta     MANTSGN1,u       ; SAVE THE RESULT.
        ldx     #0               ; SET UP WORK SPACE ON THE STACK.
        pshs    x
        pshs    x
        pshs    x
        lda     #24              ; PUT LOOP COUNT ON STACK.
        pshs    a
        tfr     s,x              ; SET UP POINTER TO WORK SPACE.
        ldd     FPACC1MN,u       ; COMPARE FPACC1 & FPACC2 MANTISSAS.
        cmpd    FPACC2MN,u       ; ARE THE UPPER 16 BITS THE SAME?
        bne     FLTDIV3          ; NO.
        lda     FPACC1MN+2,u     ; YES. COMPARE THE LOWER 8 BITS.
        cmpa    FPACC2MN+2,u
FLTDIV3: bhs     FLTDIV4         ; IS FPACC2 MANTISSA > FPACC1 MANTISSA? NO.
        inc     FPACC2EX,u       ; ADD 1 TO THE EXPONENT TO KEEP NUMBER THE SAME.
;                            DID OVERFLOW OCCUR?
        bne     FLTDIV14         ; NO. GO SHIFT THE MANTISSA RIGHT 1 BIT.
FLTDIV8: lda     #OVFERR         ; YES. GET ERROR CODE.
        orcc    #1               ; FLAG ERROR.
FLTDIV6: puls    x               ; REMOVE WORKSPACE FROM STACK.
        puls    x
        puls    x
        leas    1,s
        jsr     PULFPAC2         ; RESTORE FPACC2.
        rts                      ; RETURN.
FLTDIV4: ldd     FPACC1MN+1,u    ; DO AN INITIAL SUBTRACT IF DIVIDEND MANTISSA IS
        subd    FPACC2MN+1,u     ; GREATER THAN DIVISOR MANTISSA.
        std     FPACC1MN+1,u
        lda     FPACC1MN,u
        sbca    FPACC2MN,u
        sta     FPACC1MN,u
        dec     0,x              ; SUBTRACT 1 FROM THE LOOP COUNT.
FLTDIV14: lsr     FPACC2MN,u     ; SHIFT THE DIVISOR TO THE RIGHT 1 BIT.
        ror     FPACC2MN+1,u
        ror     FPACC2MN+2,u
        lda     FPACC1EX,u       ; GET FPACC1 EXPONENT.
        ldb     FPACC2EX,u       ; GET FPACC2 EXPONENT.
        negb                     ; ADD THE TWO'S COMPLEMENT TO SET FLAGS PROPERLY.
        pshs    b
        adda    ,s+
        bmi     FLTDIV5          ; IF RESULT MINUS CHECK CARRY FOR POSS. OVERFLOW.
        bcs     FLTDIV7          ; IF PLUS & CARRY SET ALL IS OK.
        lda     #UNFERR          ; IF NOT, UNDERFLOW ERROR.
        orcc    #1               ; FLAG ERROR.
        bra     FLTDIV6          ; RETURN WITH ERROR.
FLTDIV5: bcs     FLTDIV8         ; IF MINUS & CARRY SET OVERFLOW ERROR.
FLTDIV7: adda    #$81            ; ADD BACK BIAS+1 (THE '1' COMPENSATES FOR ALGOR.)
        sta     FPACC1EX,u       ; SAVE RESULT.
FLTDIV9: ldd     FPACC1MN,u      ; SAVE DIVIDEND IN CASE SUBTRACTION DOESN'T GO.
        std     4,x
        lda     FPACC1MN+2,u
        sta     6,x
        ldd     FPACC1MN+1,u     ; GET LOWER 16 BITS FOR SUBTRACTION.
        subd    FPACC2MN+1,u
        std     FPACC1MN+1,u     ; SAVE RESULT.
        lda     FPACC1MN,u       ; GET HIGH 8 BITS.
        sbca    FPACC2MN,u
        sta     FPACC1MN,u
        bpl     FLTDIV10         ; SUBTRACTION WENT OK. GO DO SHIFTS.
        ldd     4,x              ; RESTORE OLD DIVIDEND.
        std     FPACC1MN,u
        lda     6,x
        sta     FPACC1MN+2,u
FLTDIV10: rol     3,x            ; ROTATE CARRY INTO QUOTIENT.
        rol     2,x
        rol     1,x
        lsl     FPACC1MN+2,u     ; SHIFT DIVIDEND TO LEFT FOR NEXT SUBTRACT.
        rol     FPACC1MN+1,u
        rol     FPACC1MN,u
        dec     0,x              ; DONE YET?
        bne     FLTDIV9          ; NO. KEEP GOING.
        com     1,x              ; RESULT MUST BE COMPLEMENTED.
        com     2,x
        com     3,x
        ldd     FPACC1MN+1,u     ; DO 1 MORE SUBTRACT FOR ROUNDING.
        subd    FPACC2MN+1,u     ; ( DON'T NEED TO SAVE THE RESULT. )
        lda     FPACC1MN,u
        sbca    FPACC2MN,u       ; ( NO NEED TO SAVE THE RESULT. )
        ldd     2,x              ; GET LOW 16 BITS.
        bcc     FLTDIV11         ; IF IT DIDNT GO RESULT OK AS IS.
        andcc   #$FE             ; CLEAR THE CARRY.
        bra     FLTDIV13         ; GO SAVE THE NUMBER.
FLTDIV11: addd    #1             ; ROUND UP BY 1.
FLTDIV13: std     FPACC1MN+1,u   ; PUT IT IN FPACC1.
        lda     1,x              ; GET HIGH 8 BITS.
        adca    #0
        sta     FPACC1MN,u       ; SAVE RESULT.
        bcc     FLTDIV12         ; IF CARRY CLEAR ANSWER OK.
        ror     FPACC1MN,u       ; IF NOT OVERFLOW. ROTATE CARRY IN.
        ror     FPACC1MN+1,u
        ror     FPACC1MN+2,u
FLTDIV12: andcc   #$FE           ; NO ERRORS.
        jmp     FLTDIV6          ; RETURN.
;
;
;
;         TTL    FLTASC
;*****************************************************************************
;                                                                            *
;                FLOATING POINT TO ASCII CONVERSION SUBROUTINE               *
;                                                                            *
;        This subroutine performs floating point to ASCII conversion of      *
;        the number in FPACC1.  The ascii string is placed in a buffer       *
;        pointed to by the X index register.  The buffer must be at least    *
;        14 bytes long to contain the ASCII conversion.  The resulting       *
;        ASCII string is terminated by a zero (0) byte.  Upon exit the       *
;        X Index register will be pointing to the first character of the     *
;        string.  FPACC1 and FPACC2 will remain unchanged.                   *
;                                                                            *
;*****************************************************************************
;
;
FLTASC: equ     *
        pshs    x                ; SAVE THE POINTER TO THE STRING BUFFER.
        leax    FPACC1EX,u       ; POINT TO FPACC1.
        jsr     CHCK0            ; IS FPACC1 0?
        bne     FLTASC1          ; NO. GO CONVERT THE NUMBER.
        puls    x                ; RESTORE POINTER.
        ldd     #$3000           ; GET ASCII CHARACTER + TERMINATING BYTE.
        std     0,x              ; PUT IT IN THE BUFFER.
        rts                      ; RETURN.
FLTASC1: ldx     FPACC1EX,u      ; SAVE FPACC1.
        pshs    x
        ldx     FPACC1MN+1,u
        pshs    x
        lda     MANTSGN1,u
        pshs    a
        jsr     PSHFPAC2         ; SAVE FPACC2.
        ldx     #0
        pshs    x                ; ALLOCATE LOCALS.
        pshs    x
        pshs    x                ; SAVE SPACE FOR STRING BUFFER POINTER.
        tfr     s,y              ; POINT TO LOCALS.
        ldx     15,y             ; GET POINTER FROM STACK.
        lda     #$20             ; PUT A SPACE IN THE BUFFER IF NUMBER NOT NEGATIVE.
        tst     MANTSGN1,u       ; IS IT NEGATIVE?
        beq     FLTASC2          ; NO. GO PUT SPACE.
        clr     MANTSGN1,u       ; MAKE NUMBER POSITIVE FOR REST OF CONVERSION.
        lda     #'-'             ; YES. PUT MINUS SIGN IN BUFFER.
FLTASC2: sta     0,x
        leax    1,x              ; POINT TO NEXT LOCATION.
        stx     0,y              ; SAVE POINTER.
FLTASC5: ldx     #N9999999       ; POINT TO CONSTANT 9999999.
        jsr     GETFPAC2         ; GET INTO FPACC2.
        jsr     FLTCMP           ; COMPARE THE NUMBERS. IS FPACC1 > 9999999?
        bhi     FLTASC3          ; YES. GO DIVIDE FPACC1 BY 10.
        ldx     #P9999999        ; POINT TO CONSTANT 999999.9
        jsr     GETFPAC2         ; MOVE IT INTO FPACC2.
        jsr     FLTCMP           ; COMPARE NUMBERS. IS FPACC1 > 999999.9?
        bhi     FLTASC4          ; YES. GO CONTINUE THE CONVERSION.
        dec     2,y              ; DECREMENT THE MULT./DIV. COUNT.
        ldx     #CONST10         ; NO. MULTIPLY BY 10. POINT TO CONSTANT.
FLTASC6: jsr     GETFPAC2        ; MOVE IT INTO FPACC2.
        jsr     FLTMUL
        bra     FLTASC5          ; GO DO COMPARE AGAIN.
FLTASC3: inc     2,y             ; INCREMENT THE MULT./DIV. COUNT.
        ldx     #CONSTP1         ; POINT TO CONSTANT ".1".
        bra     FLTASC6          ; GO DIVIDE FPACC1 BY 10.
FLTASC4: ldx     #CONSTP5        ; POINT TO CONSTANT OF ".5".
        jsr     GETFPAC2         ; MOVE IT INTO FPACC2.
        jsr     FLTADD           ; ADD .5 TO NUMBER IN FPACC1 TO ROUND IT.
        ldb     FPACC1EX,u       ; GET FPACC1 EXPONENT.
        subb    #$81             ; TAKE OUT BIAS +1.
        negb                     ; MAKE IT NEGATIVE.
        addb    #23              ; ADD IN THE NUMBER OF MANTISSA BITS -1.
        bra     FLTASC17         ; GO CHECK TO SEE IF WE NEED TO SHIFT AT ALL.
FLTASC7: lsr     FPACC1MN,u      ; SHIFT MANTISSA TO THE RIGHT BY THE RESULT (MAKE
        ror     FPACC1MN+1,u     ; THE NUMBER AN INTEGER).
        ror     FPACC1MN+2,u
        decb                     ; DONE SHIFTING?
FLTASC17: bne     FLTASC7        ; NO. KEEP GOING.
        lda     #1               ; GET INITIAL VALUE OF "DIGITS AFTER D.P." COUNT.
        sta     3,y              ; INITIALIZE IT.
        lda     2,y              ; GET DECIMAL EXPONENT.
        adda    #8               ; ADD THE NUMBER OF DECIMAL +1 TO THE EXPONENT.
;                            WAS THE ORIGINAL NUMBER > 9999999?
        bmi     FLTASC8          ; YES. MUST BE REPRESENTED IN SCIENTIFIC NOTATION.
        cmpa    #8               ; WAS THE ORIGINAL NUMBER < 1?
        bhs     FLTASC8          ; YES. MUST BE REPRESENTED IN SCIENTIFIC NOTATION.
        deca                     ; NO. NUMBER CAN BE REPRESENTED IN 7 DIGITS.
        sta     3,y              ; MAKE THE DECIMAL EXPONENT THE DIGIT COUNT BEFORE
;                            THE DECIMAL POINT.
        lda     #2               ; SETUP TO ZERO THE DECIMAL EXPONENT.
FLTASC8: suba    #2              ; SUBTRACT 2 FROM THE DECIMAL EXPONENT.
        sta     2,y              ; SAVE THE DECIMAL EXPONENT.
        tst     3,y              ; DOES THE NUMBER HAVE AN INTEGER PART? (EXP. >0)
        bgt     FLTASC9          ; YES. GO PUT IT OUT.9
        lda     #'.'             ; NO. GET DECIMAL POINT.
        ldx     0,y              ; GET POINTER TO BUFFER.
        sta     0,x              ; PUT THE DECIMAL POINT IN THE BUFFER.
        leax    1,x              ; POINT TO NEXT BUFFER LOCATION.
        tst     3,y              ; IS THE DIGIT COUNT TILL EXPONENT =0?
        beq     FLTASC18         ; NO. NUMBER IS <.1
        lda     #'0'             ; YES. FORMAT NUMBER AS .0XXXXXXX
        sta     0,x              ; PUT THE 0 IN THE BUFFER.
        leax    1,x              ; POINT TO THE NEXT LOCATION.
FLTASC18: stx     0,y            ; SAVE NEW POINTER VALUE.
FLTASC9: ldx     #DECDIG         ; POINT TO THE TABLE OF DECIMAL DIGITS.
        lda     #7               ; INITIALIZE THE THE NUMBER OF DIGITS COUNT.
        sta     5,y
FLTASC10: clr     4,y            ; CLEAR THE DECIMAL DIGIT ACCUMULATOR.
FLTASC11: ldd     FPACC1MN+1,u   ; GET LOWER 16 BITS OF MANTISSA.
        subd    1,x              ; SUBTRACT LOWER 16 BITS OF CONSTANT.
        std     FPACC1MN+1,u     ; SAVE RESULT.
        lda     FPACC1MN,u       ; GET UPPER 8 BITS.
        sbca    0,x              ; SUBTRACT UPPER 8 BITS.
        sta     FPACC1MN,u       ; SAVE RESULT. UNDERFLOW?
        bcs     FLTASC12         ; YES. GO ADD DECIMAL NUMBER BACK IN.
        inc     4,y              ; ADD 1 TO DECIMAL NUMBER.
        bra     FLTASC11         ; TRY ANOTHER SUBTRACTION.
FLTASC12: ldd     FPACC1MN+1,u   ; GET FPACC1 MANTISSA LOW 16 BITS.
        addd    1,x              ; ADD LOW 16 BITS BACK IN.
        std     FPACC1MN+1,u     ; SAVE THE RESULT.
        lda     FPACC1MN,u       ; GET HIGH 8 BITS.
        adca    0,x              ; ADD IN HIGH 8 BITS OF CONSTANT.
        sta     FPACC1MN,u       ; SAVE RESULT.
        lda     4,y              ; GET DIGIT.
        adda    #$30             ; MAKE IT ASCII.
        pshs    x                ; SAVE POINTER TO CONSTANTS.
        ldx     0,y              ; GET POINTER TO BUFFER.
        sta     0,x              ; PUT DIGIT IN BUFFER.
        leax    1,x              ; POINT TO NEXT BUFFER LOCATION.
        dec     3,y              ; SHOULD WE PUT A DECIMAL POINT IN THE BUFFER YET?
        bne     FLTASC16         ; NO. CONTINUE THE CONVERSION.
        lda     #'.'             ; YES. GET DECIMAL POINT.
        sta     0,x              ; PUT IT IN THE BUFFER.
        leax    1,x              ; POINT TO THE NEXT BUFFER LOCATION.
FLTASC16: stx     0,y            ; SAVE UPDATED POINTER.
        puls    x                ; RESTORE POINTER TO CONSTANTS.
        leax    1,x              ; POINT TO NEXT CONSTANT.
        leax    1,x
        leax    1,x
        dec     5,y              ; DONE YET?
        bne     FLTASC10         ; NO. CONTINUE CONVERSION OF "MANTISSA".
        ldx     0,y              ; YES. POINT TO BUFFER STRING BUFFER.
FLTASC13: leax    -1,x           ; POINT TO LAST CHARACTER PUT IN THE BUFFER.
        lda     0,x              ; GET IT.
        cmpa    #$30             ; WAS IT AN ASCII 0?
        beq     FLTASC13         ; YES. REMOVE TRAILING ZEROS.
        leax    1,x              ; POINT TO NEXT AVAILABLE LOCATION IN BUFFER.
        ldb     2,y              ; DO WE NEED TO PUT OUT AN EXPONENT?
        beq     FLTASC15         ; NO. WE'RE DONE.
        lda     #'E'             ; YES. PUT AN 'E' IN THE BUFFER.
        sta     0,x
        leax    1,x              ; POINT TO NEXT BUFFER LOCATION.
        lda     #'+'             ; ASSUME EXPONENT IS POSITIVE.
        sta     0,x              ; PUT PLUS SIGN IN THE BUFFER.
        tstb                     ; IS IT REALLY MINUS?
        bpl     FLTASC14         ; NO. IS'S OK AS IS.
        negb                     ; YES. MAKE IT POSITIVE.
        lda     #'-'             ; PUT THE MINUS SIGN IN THE BUFFER.
        sta     0,x
FLTASC14: leax    1,x            ; POINT TO NEXT BUFFER LOCATION.
        stx     0,y              ; SAVE POINTER TO STRING BUFFER.
        lda     #-1              ; DIVIDE DECIMAL EXPONENT BY 10.
FLTASC19: inca                   ; QUOTIENT IN A,
        subb    #10
        bcc     FLTASC19
        addb    #10              ; REMAINDER IN B.
        pshs    b                ; SAVE REMAINDER.
        tfr     a,b              ; PUT QUOTIENT IN D.
        clra
        addb    #$30             ; MAKE IT ASCII.
        ldx     0,y              ; GET POINTER.
        stb     0,x              ; PUT NUMBER IN BUFFER.
        leax    1,x              ; POINT TO NEXT LOCATION.
        puls    b                ; GET SECOND DIGIT.
        addb    #$30             ; MAKE IT ASCII.
        stb     0,x              ; PUT IT IN THE BUFFER.
        leax    1,x              ; POINT TO NEXT LOCATION.
FLTASC15: clr     0,x            ; TERMINATE STRING WITH A ZERO BYTE.
        puls    x                ; CLEAR LOCALS FROM STACK.
        puls    x
        puls    x
        jsr     PULFPAC2         ; RESTORE FPACC2.
        puls    a
        sta     MANTSGN1,u
        puls    x                ; RESTORE FPACC1.
        stx     FPACC1MN+1,u
        puls    x
        stx     FPACC1EX,u
        puls    x                ; POINT TO THE START OF THE ASCII STRING.
        rts                      ; RETURN.
;
;
DECDIG: equ     *
        fcb     $0F,$42,$40      ; DECIMAL 1,000,000
        fcb     $01,$86,$A0      ; DECIMAL   100,000
        fcb     $00,$27,$10      ; DECIMAL    10,000
        fcb     $00,$03,$E8      ; DECIMAL     1,000
        fcb     $00,$00,$64      ; DECIMAL       100
        fcb     $00,$00,$0A      ; DECIMAL        10
        fcb     $00,$00,$01      ; DECIMAL         1
;
;
P9999999: equ   *                ; CONSTANT 999999.9
        fcb     $94,$74,$23,$FE
;
N9999999: equ   *                ; CONSTANT 9999999.
        fcb     $98,$18,$96,$7F
;
CONSTP5: equ    *                ; CONSTANT .5
        fcb     $80,$00,$00,$00
;
;
FLTCMP: equ     *
        tst     MANTSGN1,u       ; IS FPACC1 NEGATIVE?
        bpl     FLTCMP2          ; NO. CONTINUE WITH COMPARE.
        tst     MANTSGN2,u       ; IS FPACC2 NEGATIVE?
        bpl     FLTCMP2          ; NO. CONTINUE WITH COMPARE.
        ldd     FPACC2EX,u       ; YES. BOTH ARE NEGATIVE SO COMPARE MUST BE DONE
        cmpd    FPACC1EX,u       ; BACKWARDS. ARE THEY EQUAL SO FAR?
        bne     FLTCMP1          ; NO. RETURN WITH CONDITION CODES SET.
        ldd     FPACC2MN+1,u     ; YES. COMPARE LOWER 16 BITS OF MANTISSAS.
        cmpd    FPACC1MN+1,u
FLTCMP1: rts                     ; RETURN WITH CONDITION CODES SET.
FLTCMP2: lda     MANTSGN1,u      ; GET FPACC1 MANTISSA SIGN.
        cmpa    MANTSGN2,u       ; BOTH POSITIVE?
        bne     FLTCMP1          ; NO. RETURN WITH CONDITION CODES SET.
        ldd     FPACC1EX,u       ; GET FPACC1 EXPONENT & UPPER 8 BITS OF MANTISSA.
        cmpd    FPACC2EX,u       ; SAME AS FPACC2?
        bne     FLTCMP1          ; NO. RETURN WITH CONDITION CODES SET.
        ldd     FPACC1MN+1,u     ; GET FPACC1 LOWER 16 BITS OF MANTISSA.
        cmpd    FPACC2MN+1,u     ; COMPARE WITH FPACC2 LOWER 16 BITS OF MANTISSA.
        rts                      ; RETURN WITH CONDITION CODES SET.
;
;
;
;         TTL    INT2FLT
;*****************************************************************************
;                                                                            *
;                     UNSIGNED INTEGER TO FLOATING POINT                     *
;                                                                            *
;        This subroutine performs "unsigned" integer to floating point       *
;        conversion of a 16 bit word.  The 16 bit integer must be in the     *
;        lower 16 bits of FPACC1 mantissa.  The resulting floating point     *
;        number is returned in FPACC1.                                       *
;                                                                            *
;*****************************************************************************
;
;
UINT2FLT: equ   *
        leax    FPACC1EX,u       ; POINT TO FPACC1.
        jsr     CHCK0            ; IS IT ALREADY 0?
        bne     UINTFLT1         ; NO. GO CONVERT.
        rts                      ; YES. JUST RETURN.
UINTFLT1: lda     #$98           ; GET BIAS + NUMBER OF BITS IN MANTISSA.
        sta     FPACC1EX,u       ; INITIALIZE THE EXPONENT.
        jsr     FPNORM           ; GO MAKE IT A NORMALIZED FLOATING POINT VALUE.
        andcc   #$FE             ; NO ERRORS.
        rts                      ; RETURN.
;
;
;
;*****************************************************************************
;                                                                            *
;                      SIGNED INTEGER TO FLOATING POINT                      *
;                                                                            *
;        This routine works just like the unsigned integer to floating       *
;        point routine except the the 16 bit integer in the FPACC1           *
;        mantissa is considered to be in two's complement format.  This      *
;        will return a floating point number in the range -32768 to +32767.  *
;                                                                            *
;*****************************************************************************
;
;
SINT2FLT: equ   *
        ldd     FPACC1MN+1,u     ; GET THE LOWER 16 BITS OF FPACC1 MANTISSA.
        pshs    a                ; SAVE SIGN OF NUMBER.
        bpl     SINTFLT1         ; IF POSITIVE JUST GO CONVERT.
        coma                     ; MAKE POSITIVE.
        comb
        addd    #1               ; TWO'S COMPLEMENT.
        std     FPACC1MN+1,u     ; PUT IT BACK IN FPACC1 MANTISSA.
SINTFLT1: bsr     UINT2FLT       ; GO CONVERT.
        puls    a                ; GET SIGN OF ORIGINAL INTEGER.
        ldb     #$FF             ; GET "MINUS SIGN".
        tsta                     ; WAS THE NUMBER NEGATIVE?
        bpl     SINTFLT2         ; NO. RETURN.
        stb     MANTSGN1,u       ; YES. SET FPACC1 SIGN BYTE.
SINTFLT2: andcc   #$FE           ; NO ERRORS.
        rts                      ; RETURN.
;
;
;
;         TTL    FLT2INT
;*****************************************************************************
;                                                                            *
;                   FLOATING POINT TO INTEGER CONVERSION                     *
;                                                                            *
;        This subroutine will perform "unsigned" floating point to integer   *
;        conversion.  The floating point number if positive, will be         *
;        converted to an unsigned 16 bit integer ( 0 <= X <= 65535 ).  If    *
;        the number is negative it will be converted to a twos complement    *
;        16 bit integer.  This type of conversion will allow 16 bit          *
;        addresses to be represented as positive numbers when in floating    *
;        point format.  Any fractional number part is disguarded             *
;                                                                            *
;*****************************************************************************
;
;
FLT2INT: equ    *
        leax    FPACC1EX,u       ; POINT TO FPACC1.
        jsr     CHCK0            ; IS IT 0?
        beq     FLT2INT3         ; YES. JUST RETURN.
        ldb     FPACC1EX,u       ; GET FPACC1 EXPONENT.
        cmpb    #$81             ; IS THERE AN INTEGER PART?
        blo     FLT2INT2         ; NO. GO PUT A 0 IN FPACC1.
        tst     MANTSGN1,u       ; IS THE NUMBER NEGATIVE?
        bmi     FLT2INT1         ; YES. GO CONVERT NEGATIVE NUMBER.
        cmpb    #$90             ; IS THE NUMBER TOO LARGE TO BE MADE AN INTEGER?
        bhi     FLT2INT4         ; YES. RETURN WITH AN ERROR.
        subb    #$98             ; SUBTRACT THE BIAS PLUS THE NUMBER OF BITS.
FLT2INT5: lsr     FPACC1MN,u     ; MAKE THE NUMBER AN INTEGER.
        ror     FPACC1MN+1,u
        ror     FPACC1MN+2,u
        incb                     ; DONE SHIFTING?
        bne     FLT2INT5         ; NO. KEEP GOING.
        clr     FPACC1EX,u       ; ZERO THE EXPONENT (ALSO CLEARS THE CARRY).
        rts
FLT2INT1: cmpb    #$8F           ; IS THE NUMBER TOO SMALL TO BE MADE AN INTEGER?
        bhi     FLT2INT4         ; YES. RETURN ERROR.
        subb    #$98             ; SUBTRACT BIAS PLUS NUMBER OF BITS.
        bsr     FLT2INT5         ; GO DO SHIFT.
        ldd     FPACC1MN+1,u     ; GET RESULTING INTEGER.
        coma                     ; MAKE IT NEGATIVE.
        comb
        addd    #1               ; TWO'S COMPLEMENT.
        std     FPACC1MN+1,u     ; SAVE RESULT.
        clr     MANTSGN1,u       ; CLEAR MANTISSA SIGN. (ALSO CLEARS THE CARRY)
        rts                      ; RETURN.
FLT2INT4: lda     #TOLGSMER      ; NUMBER TOO LARGE OR TOO SMALL TO CONVERT TO INT.
        orcc    #1               ; FLAG ERROR.
        rts                      ; RETURN.
FLT2INT2: ldd     #0
        std     FPACC1EX,u       ; ZERO FPACC1.
        std     FPACC1MN+1,u     ; (ALSO CLEARS THE CARRY)
FLT2INT3: rts                    ; RETURN.
;
;
;
;         TTL    FLTSQR
;*****************************************************************************
;                                                                            *
;                         SQUARE ROOT SUBROUTINE                             *
;                                                                            *
;        This routine is used to calculate the square root of the floating   *
;        point number in FPACC1.  If the number in FPACC1 is negative an     *
;        error is returned.                                                  *
;                                                                            *
;                          WORSE CASE = 16354 CYCLES = 8177 uS @ 2MHz        *
;                                                                            *
;*****************************************************************************
;
;
FLTSQR: equ     *
        leax    FPACC1EX,u       ; POINT TO FPACC1.
        jsr     CHCK0            ; IS IT ZERO?
        bne     FLTSQR1          ; NO. CHECK FOR NEGATIVE.
        rts                      ; YES. RETURN.
FLTSQR1: tst     MANTSGN1,u      ; IS THE NUMBER NEGATIVE?
        bpl     FLTSQR2          ; NO. GO TAKE ITS SQUARE ROOT.
        lda     #NSQRTERR        ; YES. ERROR.
        orcc    #1               ; FLAG ERROR.
        rts                      ; RETURN.
FLTSQR2: jsr     PSHFPAC2        ; SAVE FPACC2.
        lda     #4               ; GET ITERATION LOOP COUNT.
        pshs    a                ; SAVE IT ON THE STACK.
        ldx     FPACC1MN+1,u     ; SAVE INITIAL NUMBER.
        pshs    x
        ldx     FPACC1EX,u
        pshs    x
        tfr     s,y              ; POINT TO IT.
        bsr     TFR1TO2          ; TRANSFER FPACC1 TO FPACC2.
        lda     FPACC2EX,u       ; GET FPACC1 EXPONENT.
        suba    #$80             ; REMOVE BIAS FROM EXPONENT.
        inca                     ; COMPENSATE FOR ODD EXPONENTS (GIVES CLOSER GUESS)
        bpl     FLTSQR3          ; IF NUMBER >1 DIVIDE EXPONENT BY 2 & ADD BIAS.
        lsra                     ; IF <1 JUST DIVIDE IT BY 2.
        bra     FLTSQR4          ; GO CALCULATE THE SQUARE ROOT.
FLTSQR3: lsra                    ; DIVIDE EXPONENT BY 2.
        adda    #$80             ; ADD BIAS BACK IN.
FLTSQR4: sta     FPACC2EX,u      ; SAVE EXPONENT/2.
FLTSQR5: jsr     FLTDIV          ; DIVIDE THE ORIGINAL NUMBER BY THE GUESS.
        jsr     FLTADD           ; ADD THE "GUESS" TO THE QUOTIENT.
        dec     FPACC1EX,u       ; DIVIDE THE RESULT BY 2 TO PRODUCE A NEW GUESS.
        bsr     TFR1TO2          ; PUT THE NEW GUESS INTO FPACC2.
        ldd     0,y              ; GET THE ORIGINAL NUMBER.
        std     FPACC1EX,u       ; PUT IT BACK IN FPACC1.
        ldd     2,y              ; GET MANTISSA LOWER 16 BITS.
        std     FPACC1MN+1,u
        dec     4,y              ; BEEN THROUGH THE LOOP 4 TIMES?
        bne     FLTSQR5          ; NO. KEEP GOING.
        ldd     FPACC2EX,u       ; THE FINAL GUESS IS THE ANSWER.
        std     FPACC1EX,u       ; PUT IT IN FPACC1.
        ldd     FPACC2MN+1,u
        std     FPACC1MN+1,u
        puls    x                ; GET RID OF ORIGINAL NUMBER.
        puls    x
        leas    1,s              ; GET RID OF LOOP COUNT VARIABLE.
        jsr     PULFPAC2         ; RESTORE FPACC2.
        andcc   #$FE             ; NO ERRORS.
        rts
;
;
TFR1TO2: equ    *
        ldd     FPACC1EX,u       ; GET FPACC1 EXPONENT & HIGH 8 BIT OF MANTISSA.
        std     FPACC2EX,u       ; PUT IT IN FPACC2.
        ldd     FPACC1MN+1,u     ; GET FPACC1 LOW 16 BITS OF MANTISSA.
        std     FPACC2MN+1,u     ; PUT IT IN FPACC2.
        lda     MANTSGN1,u       ; TRANSFER THE SIGN.
        sta     MANTSGN2,u
        rts                      ; RETURN.
;
;
;
;         TTL    FLTSIN
;*****************************************************************************
;                                                                            *
;                        FLOATING POINT SINE                                 *
;                                                                            *
;*****************************************************************************
;
;
FLTSIN: equ     *
        jsr     PSHFPAC2         ; SAVE FPACC2 ON THE STACK.
        jsr     ANGRED           ; GO REDUCE THE ANGLE TO BETWEEN +/-PI.
        pshs    b                ; SAVE THE QUAD COUNT.
        pshs    a                ; SAVE THE SINE/COSINE FLAG.
        jsr     DEG2RAD          ; CONVERT DEGREES TO RADIANS.
        puls    a                ; RESTORE THE SINE/COSINE FLAG.
FLTSIN1: jsr     SINCOS          ; GO GET THE SINE OF THE ANGLE.
        puls    a                ; RESTORE THE QUAD COUNT.
        cmpa    #2               ; WAS THE ANGLE IN QUADS 1 OR 2?
        bls     FLTSIN2          ; YES. SIGN OF THE ANSWER IS OK.
        com     MANTSGN1,u       ; NO. SINE IN QUADS 3 & 4 IS NEGATIVE.
FLTSIN2: andcc   #$FE            ; SHOW NO ERRORS.
        jsr     PULFPAC2         ; RESTORE FPACC2
        rts                      ; RETURN.
;
;
;
;        TTL    FLTCOS
;*****************************************************************************
;                                                                            *
;                        FLOATING POINT COSINE                               *
;                                                                            *
;*****************************************************************************
;
;
FLTCOS: equ     *
        jsr     PSHFPAC2         ; SAVE FPACC2 ON THE STACK.
        jsr     ANGRED           ; GO REDUCE THE ANGLE TO BETWEEN +/-PI.
        pshs    b                ; SAVE THE QUAD COUNT.
        pshs    a                ; SAVE THE SINE/COSINE FLAG.
        jsr     DEG2RAD          ; CONVERT TO RADIANS.
        puls    a                ; RESTORE THE SINE/COSINE FLAG.
        eora    #$01             ; COMPLIMENT 90'S COPMLIMENT FLAG FOR COSINE.
        jsr     SINCOS           ; GO GET THE COSINE OF THE ANGLE.
        puls    a                ; RESTORE THE QUAD COUNT.
        cmpa    #1               ; WAS THE ORIGINAL ANGLE IN QUAD 1?
        beq     FLTCOS1          ; YES. SIGN IS OK.
        cmpa    #4               ; WAS IT IN QUAD 4?
        beq     FLTCOS1          ; YES. SIGN IS OK.
        com     MANTSGN1,u       ; NO. COSINE IS NEGATIVE IN QUADS 2 & 3.
FLTCOS1: jmp     FLTSIN2         ; FLAG NO ERRORS, RESTORE FPACC2, & RETURN.
;
;
;
;         TTL    SINCOS
;*****************************************************************************
;                                                                            *
;                  FLOATING POINT SINE AND COSINE SUBROUTINE                 *
;                                                                            *
;*****************************************************************************
;
;
SINCOS: equ     *
        pshs    a                ; SAVE SINE/COSINE FLAG ON STACK.
        ldx     FPACC1MN+1,u     ; SAVE THE VALUE OF THE ANGLE.
        pshs    x
        ldx     FPACC1EX,u
        pshs    x
        lda     MANTSGN1,u
        pshs    a
        ldx     #SINFACT         ; POINT TO THE FACTORIAL TABLE.
        pshs    x                ; SAVE POINTER TO THE SINE FACTORIAL TABLE.
        pshs    x                ; JUST ALLOCATE ANOTHER LOCAL (VALUE NOT IMPORTANT)
        lda     #$4              ; GET INITIAL LOOP COUNT.
        pshs    a                ; SAVE AS LOCAL ON STACK
        tfr     s,y              ; POINT TO LOCALS.
        jsr     TFR1TO2          ; TRANSFER FPACC1 TO FPACC2.
        jsr     FLTMUL           ; GET X^2 IN FPACC1.
        tst     10,y             ; ARE WE DOING THE SINE?
        beq     SINCOS7          ; YES. GO DO IT.
        ldx     #COSFACT         ; NO. GET POINTER TO COSINE FACTORIAL TABLE.
        stx     1,y              ; SAVE IT.
        jsr     TFR1TO2          ; COPY X^2 INTO FPACC2.
        bra     SINCOS4          ; GENERATE EVEN POWERS OF "X" FOR COSINE.
SINCOS7: jsr     EXG1AND2        ; PUT X^2 IN FPACC2 & X IN FPACC1.
SINCOS1: jsr     FLTMUL          ; CREATE X^3,5,7,9 OR X^2,4,6,8.
SINCOS4: ldx     FPACC1MN+1,u    ; SAVE EACH ONE ON THE STACK.
        pshs    x
        ldx     FPACC1EX,u
        pshs    x
        lda     MANTSGN1,u
        pshs    a                ; SAVE THE MANTISSA SIGN.
        dec     0,y              ; HAVE WE GENERATED ALL THE POWERS YET?
        bne     SINCOS1          ; NO. GO DO SOME MORE.
        lda     #$4              ; SET UP LOOP COUNT.
        sta     0,y
        tfr     s,x              ; POINT TO POWERS ON THE STACK.
SINCOS2: stx     3,y             ; SAVE THE POINTER.
        ldx     1,y              ; GET THE POINTER TO THE FACTORIAL CONSTANTS.
        jsr     GETFPAC2         ; PUT THE NUMBER IN FPACC2.
        leax    1,x              ; POINT TO THE NEXT CONSTANT.
        leax    1,x
        leax    1,x
        leax    1,x
        stx     1,y              ; SAVE THE POINTER.
        ldx     3,y              ; GET POINTER TO POWERS.
        lda     0,x              ; GET NUMBER SIGN.
        sta     MANTSGN1,u       ; PUT IN FPACC1 MANTISSA SIGN.
        ldd     1,x              ; GET LOWER 16-BITS OF THE MANTISSA.
        std     FPACC1EX,u       ; PUT IN FPACC1 MANTISSA.
        ldd     3,x              ; GET HIGH 8 BITS OF THE MANTISSA & EXPONENT.
        std     FPACC1MN+1,u     ; PUT IT IN FPACC1 EXPONENT & MANTISSA.
        jsr     FLTMUL           ; MULTIPLY THE TWO.
        ldx     3,y              ; GET POINTER TO POWERS BACK.
        ldd     FPACC1MN+1,u     ; SAVE RESULT WHERE THE POWER OF X WAS.
        std     3,x
        ldd     FPACC1EX,u
        std     1,x
        lda     MANTSGN1,u       ; SAVE SIGN.
        sta     0,x
        leax    1,x              ; POINT TO THE NEXT POWER.
        leax    1,x
        leax    1,x
        leax    1,x
        leax    1,x
        dec     0,y              ; DONE?
        bne     SINCOS2          ; NO. GO DO ANOTHER MULTIPLICATION.
        lda     #$3              ; GET LOOP COUNT.
        sta     0,y              ; SAVE IT.
SINCOS3: ldx     3,y             ; POINT TO RESULTS ON THE STACK.
        leax    -1,x             ; POINT TO PREVIOUS RESULT.
        leax    -1,x
        leax    -1,x
        leax    -1,x
        leax    -1,x
        stx     3,y              ; SAVE THE NEW POINTER.
        lda     0,x              ; GET NUMBERS SIGN.
        sta     MANTSGN2,u       ; PUT IT IN FPACC2.
        ldd     1,x              ; GET LOW 16 BITS OF THE MANTISSA.
        std     FPACC2EX,u       ; PUT IN FPACC2.
        ldd     3,x              ; GET HIGH 8 BIT & EXPONENT.
        std     FPACC2MN+1,u     ; PUT IN FPACC2.
        jsr     FLTADD           ; GO ADD THE TWO NUMBERS.
        dec     0,y              ; DONE?
        bne     SINCOS3          ; NO. GO ADD THE NEXT TERM IN.
        tst     10,y             ; ARE WE DOING THE SINE?
        beq     SINCOS5          ; YES. GO PUT THE ORIGINAL ANGLE INTO FPACC2.
        ldx     #ONE             ; NO. FOR COSINE PUT THE CONSTANT 1 INTO FPACC2.
        jsr     GETFPAC2
        bra     SINCOS6          ; GO ADD IT TO THE SUM OF THE TERMS.
SINCOS5: lda     5,y             ; GET THE VALUE OF THE ORIGINAL ANGLE.
        sta     MANTSGN2,u       ; PUT IT IN FPACC2.
        ldd     6,y
        std     FPACC2EX,u
        ldd     8,y
        std     FPACC2MN+1,u
SINCOS6: jsr     FLTADD          ; GO ADD IT TO THE SUM OF THE TERMS.
        tfr     s,x              ; NOW CLEAN UP THE STACK.
        exg     d,x              ; PUT STACK IN D.
        addd    #31              ; CLEAR ALL THE TERMS & TEMPS OFF THE STACK.
        exg     d,x
        tfr     x,s              ; UPDATE THE STACK POINTER.
        rts                      ; RETURN.
;
;
ANGRED: equ     *
        clra                     ; INITIALIZE THE 45'S COMPLIMENT FLAG.
        pshs    a                ; PUT IT ON THE STACK.
        inca                     ; INITIALIZE THE QUAD COUNT TO 1.
        pshs    a                ; PUT IT ON THE STACK.
        tfr     s,y              ; POINT TO IT.
        ldx     #THREE60         ; POINT TO THE CONSTANT 360.
        jsr     GETFPAC2         ; GET IT INTO FPACC.
        tst     MANTSGN1,u       ; IS THE INPUT ANGLE NEGATIVE:
        bpl     ANGRED1          ; NO. SKIP THE ADD.
        jsr     FLTADD           ; YES. MAKE THE ANGLE POSITIVE BY ADDING 360 DEG.
ANGRED1: dec     FPACC2EX,u      ; MAKE THE CONSTANT IN FPACC2 90 DEGREES.
        dec     FPACC2EX,u
ANGRED2: jsr     FLTCMP          ; IS THE ANGLE LESS THAN 90 DEGREES ALREADY?
        bls     ANGRED3          ; YES. RETURN WITH QUAD COUNT.
        jsr     FLTSUB           ; NO. REDUCE ANGLE BY 90 DEGREES.
        inc     0,y              ; INCREMENT THE QUAD COUNT.
        bra     ANGRED2          ; GO SEE IF IT'S LESS THAN 90 NOW.
ANGRED3: lda     0,y             ; GET THE QUAD COUNT.
        cmpa    #1               ; WAS THE ORIGINAL ANGLE IN QUAD 1?
        beq     ANGRED4          ; YES. COMPUTE TRIG FUNCTION AS IS.
        cmpa    #3               ; NO. WAS THE ORIGINAL ANGLE IN QUAD 3?
        beq     ANGRED4          ; YES. COMPUTE THE TRIG FUNCTION AS IF IN QUAD 1.
        lda     #$FF             ; NO. MUST COMPUTE THE TRIG FUNCTION OF THE 90'S
        sta     MANTSGN1,u       ; COMPLIMENT ANGLE.
        jsr     FLTADD           ; ADD 90 DEGREES TO THE NEGATED ANGLE.
ANGRED4: dec     FPACC2EX,u      ; MAKE THE ANGLE IN FPACC2 45 DEGREES.
        jsr     FLTCMP           ; IS THE ANGLE < 45 DEGREES?
        bls     ANGRED5          ; YES. IT'S OK AS IT IS.
        inc     FPACC2EX,u       ; NO. MUST GET THE 90'S COMPLIMENT.
        lda     #$FF             ; MAKE FPACC1 NEGATIVE.
        sta     MANTSGN1,u
        jsr     FLTADD           ; GET THE 90'S COMPLIMENT.
        inc     1,y              ; SET THE FLAG.
ANGRED5: puls    b               ; GET THE QUAD COUNT.
        puls    a                ; GET THE COMPLIMENT FLAG.
        rts                      ; RETURN WITH THE QUAD COUNT & COMPLIMENT FLAG.
;
;
EXG1AND2: equ   *
        ldd     FPACC1EX,u
        ldx     FPACC2EX,u
        std     FPACC2EX,u
        stx     FPACC1EX,u
        ldd     FPACC1MN+1,u
        ldx     FPACC2MN+1,u
        std     FPACC2MN+1,u
        stx     FPACC1MN+1,u
        lda     MANTSGN1,u
        ldb     MANTSGN2,u
        sta     MANTSGN2,u
        stb     MANTSGN1,u
        rts                      ; RETURN.
;
;
SINFACT: equ    *
        fcb     $6E,$38,$EF,$1D  ; +(1/9!)
        fcb     $74,$D0,$0D,$01  ; -(1/7!)
        fcb     $7A,$08,$88,$89  ; +(1/5!)
        fcb     $7E,$AA,$AA,$AB  ; -(1/3!)
;
;
COSFACT: equ    *
        fcb     $71,$50,$0D,$01  ; +(1/8!)
        fcb     $77,$B6,$0B,$61  ; -(1/6!)
        fcb     $7C,$2A,$AA,$AB  ; +(1/4!)
        fcb     $80,$80,$00,$00  ; -(1/2!)
;
;
ONE:    fcb     $81,$00,$00,$00  ; 1.0
PI:     fcb     $82,$49,$0F,$DB  ; 3.1415927
THREE60: fcb    $89,$34,$00,$00  ; 360.0
;
;
;
;         TTL    FLTTAN
;*****************************************************************************
;                                                                            *
;                        FLOATING POINT TANGENT                              *
;                                                                            *
;*****************************************************************************
;
;
FLTTAN: equ     *
        jsr     PSHFPAC2         ; SAVE FPACC2 ON THE STACK.
        jsr     TFR1TO2          ; PUT A COPY OF THE ANGLE IN FPACC2.
        jsr     FLTCOS           ; GET COSINE OF THE ANGLE.
        jsr     EXG1AND2         ; PUT RESULT IN FPACC2 & PUT ANGLE IN FPACC1.
        jsr     FLTSIN           ; GET SIN OF THE ANGLE.
        jsr     FLTDIV           ; GET TANGENT OF ANGLE BY DOING SIN/COS.
        bcc     FLTTAN1          ; IF CARRY CLEAR, ANSWER OK.
        ldx     #MAXNUM          ; TANGENT OF 90 WAS ATTEMPTED. PUT LARGEST
        jsr     GETFPAC1         ; NUMBER IN FPACC1.
        lda     #TAN90ERR        ; GET ERROR CODE IN A.
FLTTAN1: jsr     PULFPAC2        ; RESTORE FPACC2.
        rts                      ; RETURN.
;
;
MAXNUM: equ     *
        fcb     $FE,$7F,$FF,$FF  ; LARGEST POSITIVE NUMBER WE CAN HAVE.
;
;
;
;         TTL    TRIGUTIL
;*****************************************************************************
;                                                                            *
;                              TRIG UTILITIES                                *
;                                                                            *
;        The routines "DEG2RAD" and "RAD2DEG" are used to convert angles     *
;        from degrees-to-radians and radians-to-degrees respectively. The    *
;        routine "GETPI" will place the value of PI into FPACC1. This        *
;        routine should be used if the value of PI is needed in calculations *
;        since it is accurate to the full 24-bits of the mantissa.           *
;                                                                            *
;*****************************************************************************
;
;
DEG2RAD: equ    *
        jsr     PSHFPAC2         ; SAVE FPACC2.
        ldx     #PIOV180         ; POINT TO CONVERSION CONSTANT PI/180.
DEG2RAD1: jsr     GETFPAC2       ; PUT IT INTO FPACC2.
        jsr     FLTMUL           ; CONVERT DEGREES TO RADIANS.
        jsr     PULFPAC2         ; RESTORE FPACC2.
        rts                      ; RETURN. (NOTE! DON'T REPLACE THE "JSR/RTS" WITH
;                            A "JMP" IT WILL NOT WORK.)
;
;
RAD2DEG: equ    *
        jsr     PSHFPAC2         ; SAVE FPACC2.
        ldx     #C180OVPI        ; POINT TO CONVERSION CONSTANT 180/PI.
        bra     DEG2RAD1         ; GO DO CONVERSION & RETURN.
;
;
GETPI:  equ     *
        ldx     #PI              ; POINT TO CONSTANT "PI".
        jmp     GETFPAC1         ; PUT IT IN FPACC1 AND RETURN.
;
;
PIOV180: equ    *
        fcb     $7B,$0E,$FA,$35
;
C180OVPI: equ   *
        fcb     $86,$65,$2E,$E1
;
;
;
;         TTL    PSHPULFPAC2
;*****************************************************************************
;                                                                            *
;        The following two subroutines, PSHFPAC2 & PULPFAC2, push FPACC2     *
;        onto and pull FPACC2 off of the hardware stack respectively.        *
;        The number is stored in the "memory format".                        *
;                                                                            *
;*****************************************************************************
;
;
PSHFPAC2: equ   *
        puls    x                ; GET THE RETURN ADDRESS OFF OF THE STACK.
        pshs    x                ; ALLOCATE FOUR BYTES OF STACK SPACE.
        pshs    x
        exg     d,x              ; PUT THE RETURN ADDRESS IN D.
        tfr     s,x              ; POINT TO THE STORAGE AREA.
        pshs    b                ; PUT THE RETURN ADDRESS BACK ON THE STACK.
        pshs    a
        jmp     PUTFPAC2         ; GO PUT FPACC2 ON THE STACK & RETURN.
;
;
PULFPAC2: equ   *
        pshs    cc,a             ; KEEP THE CALLER'S ERROR FLAG AND CODE.
        leax    4,s              ; POINT TO THE SAVED NUMBER.
        jsr     GETFPAC2         ; RESTORE FPACC2.
        puls    cc,a
        puls    x                ; GET THE RETURN ADDRESS OFF THE STACK.
        leas    1,s              ; REMOVE THE NUMBER FROM THE STACK.
        leas    1,s
        leas    1,s
        leas    1,s
        jmp     0,x              ; RETURN.
;
;
;
;         TTL    GETFPAC
;*****************************************************************************
;                                                                            *
;                           GETFPACx SUBROUTINE                              *
;                                                                            *
;       The GETFPAC1 and GETFPAC2 subroutines get a floating point number    *
;       stored in memory and put it into either FPACC1 or FPACC2 in a format *
;       that is expected by all the floating point math routines. These      *
;       routines may easily be replaced to convert any binary floating point *
;       format (i.e. IEEE format) to the format required by the math         *
;       routines.  The "memory" format converted by these routines is shown  *
;       below:                                                               *
;                                                                            *
;       31_______24 23 22_____________________0                              *
;        exponent   s         mantissa                                       *
;                                                                            *
;       The exponent is biased by 128 to facilitate floating point           *
;       comparisons.  The sign bit is 0 for positive numbers and 1           *
;       for negative numbers.  The mantissa is stored in hidden bit          *
;       normalized format so that 24 bits of precision can be obtained.      *
;       Since a normalized floating point number always has its most         *
;       significant bit set, we can use the 24th bit to hold the mantissa    *
;       sign.  This allows us to get 24 bits of precision in the mantissa    *
;       and store the entire number in just 4 bytes.  The format required by *
;       the math routines uses a seperate byte for the sign, therfore each   *
;       floating point accumulator requires five bytes.                      *
;                                                                            *
;*****************************************************************************
;
;
GETFPAC1: equ   *
        ldd     0,x              ; GET THE EXPONENT & HIGH BYTE OF THE MANTISSA,
        beq     GETFP12          ; IF NUMBER IS ZERO, SKIP SETTING THE MS BIT.
        clr     MANTSGN1,u       ; SET UP FOR POSITIVE NUMBER.
        tstb                     ; IS NUMBER NEGATIVE?
        andcc   #$FE             ; CLEAR C AS THE M68HC11'S TST DOES.
        bpl     GETFP11          ; NO. LEAVE SIGN ALONE.
        com     MANTSGN1,u       ; YES. SET SIGN TO NEGATIVE.
GETFP11: orb     #$80            ; RESTORE MOST SIGNIFICANT BIT IN MANTISSA.
GETFP12: std     FPACC1EX,u      ; PUT IN FPACC1.
        ldd     2,x              ; GET LOW 16-BITS OF THE MANTISSA.
        std     FPACC1MN+1,u     ; PUT IN FPACC1.
        rts                      ; RETURN.
;
;
GETFPAC2: equ   *
        ldd     0,x              ; GET THE EXPONENT & HIGH BYTE OF THE MANTISSA,
        beq     GETFP22          ; IF NUMBER IS 0, SKIP SETTING THE MS BIT.
        clr     MANTSGN2,u       ; SET UP FOR POSITIVE NUMBER.
        tstb                     ; IS NUMBER NEGATIVE?
        andcc   #$FE             ; CLEAR C AS THE M68HC11'S TST DOES.
        bpl     GETFP21          ; NO. LEAVE SIGN ALONE.
        com     MANTSGN2,u       ; YES. SET SIGN TO NEGATIVE.
GETFP21: orb     #$80            ; RESTORE MOST SIGNIFICANT BIT IN MANTISSA.
GETFP22: std     FPACC2EX,u      ; PUT IN FPACC1.
        ldd     2,x              ; GET LOW 16-BITS OF THE MANTISSA.
        std     FPACC2MN+1,u     ; PUT IN FPACC1.
        rts                      ; RETURN.
;
;
;
;         TTL    PUTFPAC
;*****************************************************************************
;                                                                            *
;                        PUTFPACx SUBROUTINE                                 *
;                                                                            *
;       These two subroutines perform to opposite function of GETFPAC1 and   *
;       GETFPAC2. Again, these routines are used to convert from the         *
;       internal format used by the floating point package to a "memory"     *
;       format. See the GETFPAC1 and GETFPAC2, documentation for a           *
;       description of the "memory" format.                                  *
;                                                                            *
;*****************************************************************************
;
;
PUTFPAC1: equ   *
        ldd     FPACC1EX,u       ; GET FPACC1 EXPONENT & UPPER 8 BITS OF MANT.
        tst     MANTSGN1,u       ; IS THE NUMBER NEGATIVE?
        andcc   #$FE             ; CLEAR C AS THE M68HC11'S TST DOES.
        bmi     PUTFP11          ; YES.  LEAVE THE M.S. BIT SET.
        andb    #$7F             ; NO.  CLEAR THE M.S. BIT.
PUTFP11: std     0,x             ; SAVE IT IN MEMORY
        ldd     FPACC1MN+1,u     ; GET L.S. 16 BITS OF THE MANTISSA.
        std     2,x
        rts
;
;
PUTFPAC2: equ   *
        ldd     FPACC2EX,u       ; GET FPACC1 EXPONENT & UPPER 8 BITS OF MANT.
        tst     MANTSGN2,u       ; IS THE NUMBER NEGATIVE?
        andcc   #$FE             ; CLEAR C AS THE M68HC11'S TST DOES.
        bmi     PUTFP21          ; YES.  LEAVE THE M.S. BIT SET.
        andb    #$7F             ; NO.  CLEAR THE M.S. BIT.
PUTFP21: std     0,x             ; SAVE IT IN MEMORY
        ldd     FPACC2MN+1,u     ; GET L.S. 16 BITS OF THE MANTISSA.
        std     2,x
        rts
