;;; -*- mode: asm; mode: flyspell-prog; -*-
;;; HC11FP ported to the MC68HC16 from ../mc68hc11/hc11fp.inc. The CPU16
;;; takes most M68HC11 instructions as they are, but its JSR stacks the
;;; PC and the CCR and its RTS pulls both: PSHFPAC2 and PULFPAC2, which
;;; keep FPACC2 under the return address, move that 4-byte frame
;;; instead, PULFPAC2 through E so that D and the carry stay as GETFPAC2
;;; leaves them. Four branches that no longer reach are long, and DECDIG
;;; is padded so the code after it stays word aligned. Each replaced
;;; line is kept as a comment in its original text. The other frames,
;;; read through TSX and TSY, keep their offsets: the CPU16 pushes a
;;; byte at a time, and its TSX adds 2 to SP where the M68HC11's adds 1.
;;;
;;; HC11FP, the MC68HC11 floating-point package of Motorola application
;;; note AN974 by Gordon Doughman, 1986, converted to this assembler's
;;; syntax from hc11fp.asm in the 68hc11 archive on mirrors.nic.funet.fi.
;;; Its notice, kept below, reads: "The source code for this floating point
;;; package for the MC68HC11 may be freely distributed under the rules
;;; of public domain. However it is a copyrighted work and as such may
;;; not be sold as a product or be included as part of a product for
;;; sale without the express permission of the author. Any object code
;;; produced by the source code may be included as part of a product
;;; for sale."
;;;
;;; The two ORGs, the FPACC1 and FPACC2 RMBs and the TTLs are kept as
;;; comments in their original text: the includer places the code and
;;; defines FPACC1EX to MANTSGN2, ten bytes in the direct page, before
;;; including this. "*" comments and the comment fields start with ";"
;;; and character constants are closed ('-'). Assembled at C000 with
;;; the accumulators at 0000, every byte matches the AN974 listing but
;;; two the listing misprints: 3E for ADDD 2,X's E3 at C1EA and 73 for
;;; JMP's 7E at C2D6.
;;;
;;; Each routine works on FPACC1 and FPACC2 and returns the result in
;;; FPACC1; GETFPACx and PUTFPACx convert the 4-byte memory format, an
;;; exponent biased by 128 and a sign over a hidden-bit 24-bit mantissa.
;;; Errors return with C set and the code in A. Where a routine returns
;;; straight from PULFPAC2 (FLTADD, FLTSUB, FLTMUL, FLTDIV and FLTSQR
;;; past their first checks, and ASCFLT on success), C and A are what
;;; its GETFPAC2 leaves: C set if FPACC2 is negative, A from FPACC2, so
;;; an overflow or underflow they flag is lost.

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
        pshx                     ; SAVE POINTER TO ASCII STRING.
        jsr     PSHFPAC2         ; SAVE FPACC2.
        ldx     #0               ; PUSH ZEROS ON STACK TO INITIALIZE LOCALS.
        pshx                     ; ALLOCATE 2 BYTES FOR LOCALS.
        stx     FPACC1EX         ; CLEAR FPACC1.
        stx     FPACC1EX+2
        clr     MANTSGN1         ; MAKE THE MANTISSA SIGN POSITIVE INITIALLY.
        tsy                      ; POINT TO LOCALS.
        ldx     6,y              ; GET POINTER TO ASCII STRING.
ASCFLT1: ldaa   0,x              ; GET 1ST CHARACTER IN STRING.
        jsr     NUMERIC          ; IS IT A NUMBER.
        bcs     ASCFLT4          ; YES. GO PROCESS IT.
;
;        LEADING MINUS SIGN ENCOUNTERED?
;
ASCFLT2: cmpa   #'-'             ; NO. IS IT A MINUS SIGN?
        bne     ASCFLT3          ; NO. GO CHECK FOR DECIMAL POINT.
        com     MANTSGN1         ; YES. SET MANTISSA SIGN. LEADING MINUS BEFORE?
        inx                      ; POINT TO NEXT CHARACTER.
        ldaa    0,x              ; GET IT.
        jsr     NUMERIC          ; IS IT A NUMBER?
        bcs     ASCFLT4          ; YES. GO PROCESS IT.
;
;        LEADING DECIMAL POINT?
;

ASCFLT3: cmpa   #'.'             ; IS IT A DECIMAL POINT?
        bne     ASCFLT5          ; NO. FORMAT ERROR.
        inx                      ; YES. POINT TO NEXT CHARACTER.
        ldaa    0,x              ; GET IT.
        jsr     NUMERIC          ; MUST HAVE AT LEAST ONE DIGIT AFTER D.P.
        bcc     ASCFLT5          ; GO REPORT ERROR.
        jmp     ASCFLT11         ; GO BUILD FRACTION.
;
;        FLOATING POINT FORMAT ERROR
;
ASCFLT5: ins                     ; DE-ALLOCATE LOCALS.
        ins
        jsr     PULFPAC2         ; RESTORE FPACC2.
        pulx                     ; GET POINTER TO TERMINATING CHARACTER IN STRING.
        ldaa    #FLTFMTER        ; FORMAT ERROR.
        sec                      ; SET ERROR FLAG.
        rts                      ; RETURN.
;
;        PRE DECIMAL POINT MANTISSA BUILD
;
ASCFLT4: ldaa   0,x
        jsr     NUMERIC
;         BCC    ASCFLT10
        lbcc    ASCFLT10
        jsr     ADDNXTD
        inx
        bcc     ASCFLT4
;
;        PRE DECIMAL POINT MANTISSA OVERFLOW
;
ASCFLT6: inc    FPACC1EX         ; INC FOR EACH DIGIT ENCOUNTERED PRIOR TO D.P.
        ldaa    0,x              ; GET NEXT CHARACTER.
        inx                      ; POINT TO NEXT.
        jsr     NUMERIC          ; IS IT S DIGIT?
        bcs     ASCFLT6          ; YES. KEEP BUILDING POWER 10 MANTISSA.
        cmpa    #'.'             ; NO. IS IT A DECIMAL POINT?
        bne     ASCFLT7          ; NO. GO CHECK FOR THE EXPONENT.
;
;        ANY FRACTIONAL DIGITS ARE NOT SIGNIFIGANT
;
ASCFLT8: ldaa   0,x              ; GET THE NEXT CHARACTER.
        jsr     NUMERIC          ; IS IT A DIGIT?
        bcc     ASCFLT7          ; NO. GO CHECK FOR AN EXPONENT.
        inx                      ; POINT TO THE NEXT CHARACTER.
        bra     ASCFLT8          ; FLUSH REMAINING DIGITS.
ASCFLT7: cmpa   #'E'             ; NO. IS IT THE EXPONENT?
        beq     ASCFLT13         ; YES. GO PROCESS IT.
        jmp     FINISH           ; NO. GO FINISH THE CONVERSION.
;
;        PROCESS THE EXPONENT
;
ASCFLT13: inx                    ; POINT TO NEXT CHARACTER.
        ldaa    0,x              ; GET THE NEXT CHARACTER.
        jsr     NUMERIC          ; SEE IF IT'S A DIGIT.
        bcs     ASCFLT9          ; YES. GET THE EXPONENT.
        cmpa    #'-'             ; NO. IS IT A MINUS SIGN?
        beq     ASCFLT15         ; YES. GO FLAG A NEGATIVE EXPONENT.
        cmpa    #'+'             ; NO. IS IT A PLUS SIGN?
        beq     ASCFLT16         ; YES. JUST IGNORE IT.
        bra     ASCFLT5          ; NO. FORMAT ERROR.
ASCFLT15: com   EXPSIGN,y        ; FLAG A NEGATIVE EXPONENT. IS IT 1ST?
ASCFLT16: inx                    ; POINT TO NEXT CHARACTER.
        ldaa    0,x              ; GET NEXT CHARACTER.
        jsr     NUMERIC          ; IS IT A NUMBER?
        bcc     ASCFLT5          ; NO. FORMAT ERROR.
ASCFLT9: suba   #$30             ; MAKE IT BINARY.
        staa    PWR10EXP,y       ; BUILD THE POWER 10 EXPONENT.
        inx                      ; POINT TO NEXT CHARACTER.
        ldaa    0,x              ; GET IT.
        jsr     NUMERIC          ; IS IT NUMERIC?
        bcc     ASCFLT14         ; NO. GO FINISH UP THE CONVERSION.
        ldab    PWR10EXP,y       ; YES. GET PREVIOUS DIGIT.
        lslb                     ; MULT. BY 2.
        lslb                     ; NOW BY 4.
        addb    PWR10EXP,y       ; BY 5.
        lslb                     ; BY 10.
        suba    #$30             ; MAKE SECOND DIGIT BINARY.
        aba                      ; ADD IT TO FIRST DIGIT.
        staa    PWR10EXP,y
        cmpa    #38              ; IS THE EXPONENT OUT OF RANGE?
;         BHI    ASCFLT5      YES. REPORT ERROR.
        lbhi    ASCFLT5          ; YES. REPORT ERROR.
ASCFLT14: ldaa  PWR10EXP,y       ; GET POWER 10 EXPONENT.
        tst     EXPSIGN,y        ; WAS IT NEGATIVE?
        bpl     ASCFLT12         ; NO. GO ADD IT TO BUILT 10 PWR EXPONENT.
        nega
ASCFLT12: adda  FPACC1EX         ; FINAL TOTAL PWR 10 EXPONENT.
        staa    FPACC1EX         ; SAVE RESULT.
;         BRA    FINISH       GO FINISH UP CONVERSION.
        lbra    FINISH           ; GO FINISH UP CONVERSION.
;
;        PRE-DECIMAL POINT NON-DIGIT FOUND, IS IT A DECIMAL POINT?
;
ASCFLT10: cmpa  #'.'             ; IS IT A DECIMAL POINT?
        bne     ASCFLT7          ; NO. GO CHECK FOR THE EXPONENT.
        inx                      ; YES. POINT TO NEXT CHARACTER.
;
;        POST DECIMAL POINT PROCESSING
;
ASCFLT11: ldaa  0,x              ; GET NEXT CHARACTER.
        jsr     NUMERIC          ; IS IT NUMERIC?
        bcc     ASCFLT7          ; NO. GO CHECK FOR EXPONENT.
        bsr     ADDNXTD          ; YES. ADD IN THE DIGIT.
        inx                      ; POINT TO THE NEXT CHARACTER.
;         BCS    ASCFLT8      IF OVER FLOW, FLUSH REMAINING DIGITS.
        lbcs    ASCFLT8          ; IF OVER FLOW, FLUSH REMAINING DIGITS.
        dec     FPACC1EX         ; ADJUST THE 10 POWER EXPONENT.
        bra     ASCFLT11         ; PROCESS ALL FRACTIONAL DIGITS.
;
;
;
ADDNXTD: ldaa   FPACC1MN         ; GET UPPER 8 BITS.
        staa    FPACC2MN         ; COPY INTO FPAC2.
        ldd     FPACC1MN+1       ; GET LOWER 16 BITS OF MANTISSA.
        std     FPACC2MN+1       ; COPY INTO FPACC2.
        lsld                     ; MULT. BY 2.
        rol     FPACC1MN         ; OVERFLOW?
        bcs     ADDNXTD1         ; YES. DON'T ADD THE DIGIT IN.
        lsld                     ; MULT BY 4.
        rol     FPACC1MN         ; OVERFLOW?
        bcs     ADDNXTD1         ; YES. DON'T ADD THE DIGIT IN.
        addd    FPACC2MN+1       ; BY 5.
        psha                     ; SAVE A.
        ldaa    FPACC1MN         ; GET UPPER 8 BITS.
        adca    #0               ; ADDIN POSSABLE CARRY FROM LOWER 16 BITS.
        adda    FPACC2MN         ; ADD IN UPPER 8 BITS.
        staa    FPACC1MN         ; SAVE IT.
        pula                     ; RESTORE A.
        bcs     ADDNXTD1         ; OVERFLOW? IF SO DON'T ADD IT IN.
        lsld                     ; BY 10.
        rol     FPACC1MN
        std     FPACC1MN+1       ; SAVE THE LOWER 16 BITS.
        bcs     ADDNXTD1         ; OVERFLOW? IF SO DON'T ADD IT IN.
        ldab    0,x              ; GET CURRENT DIGIT.
        subb    #$30             ; MAKE IT BINARY.
        clra                     ; 16-BIT.
        addd    FPACC1MN+1       ; ADD IT IN TO TOTAL.
        std     FPACC1MN+1       ; SAVE THE RESULT.
        ldaa    FPACC1MN         ; GET UPPER 8 BITS.
        adca    #0               ; ADD IN POSSIBLE CARRY. OVERFLOW?
        bcs     ADDNXTD1         ; YES. COPY OLD MANTISSA FROM FPACC2.
        staa    FPACC1MN         ; NO. EVERYHING OK.
        rts                      ; RETURN.
ADDNXTD1: ldd   FPACC2MN+1       ; RESTORE THE ORIGINAL MANTISSA BECAUSE
        std     FPACC1MN+1       ; OF OVERFLOW.
        ldaa    FPACC2MN
        staa    FPACC1MN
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
        ldx     #FPACC1EX        ; POINT TO FPACC1.
        jsr     CHCK0            ; SEE IF THE NUMBER IS ZERO.
        beq     FINISH3          ; QUIT IF IT IS.
        ldaa    FPACC1EX         ; GET THE POWER 10 EXPONENT.
        staa    PWR10EXP,y       ; SAVE IT.
        ldaa    #$80+24          ; SET UP INITIAL EXPONENT (# OF BITS + BIAS).
        staa    FPACC1EX
        jsr     FPNORM           ; GO NORMALIZE THE MANTISSA.
        tst     PWR10EXP,y       ; IS THE POWER 10 EXPONENT POSITIVE OR ZERO?
        beq     FINISH3          ; IT'S ZERO, WE'RE DONE.
        bpl     FINISH1          ; IT'S POSITIVE MULTIPLY BY 10.
        ldx     #CONSTP1         ; NO. GET CONSTANT .1 (DIVIDE BY 10).
        jsr     GETFPAC2         ; GET CONSTANT INTO FPACC2.
        neg     PWR10EXP,y       ; MAKE THE POWER 10 EXPONENT POSITIVE.
        bra     FINISH2          ; GO DO THE MULTIPLIES.
FINISH1: ldx    #CONST10         ; GET CONSTANT '10' TO MULTIPLY BY.
        jsr     GETFPAC2         ; GET CONSTANT INTO FPACC2.
FINISH2: jsr    FLTMUL           ; GO MULTIPLY FPACC1 BY FPACC2, RESULT IN FPACC1.
        dec     PWR10EXP,y       ; DECREMENT THE POWER 10 EXPONENT.
        bne     FINISH2          ; GO CHECK TO SEE IF WE'RE DONE.
FINISH3: ins                     ; DE-ALLOCATE LOCALS.
        ins
        jsr     PULFPAC2         ; RESTORE FPACC2.
        pulx                     ; GET POINTER TO TERMINATING CHARACTER IN STRING.
        rts                      ; RETURN WITH NUMBER IN FPACC1.
;
;
NUMERIC: equ    *
        cmpa    #'0'             ; IS IT LESS THAN AN ASCII 0?
        blo     NUMERIC1         ; YES. NOT NUMERIC.
        cmpa    #'9'             ; IS IT GREATER THAN AN ASCII 9?
        bhi     NUMERIC1         ; YES. NOT NUMERIC.
        sec                      ; IT WAS NUMERIC. SET THE CARRY.
        rts                      ; RETURN.
NUMERIC1: clc                    ; NON-NUMERIC CHARACTER. CLEAR THE CARRY.
        rts                      ; RETURN.
;
FPNORM: equ     *
        ldx     #FPACC1EX        ; POINT TO FPACC1.
        bsr     CHCK0            ; CHECK TO SEE IF IT'S 0.
        beq     FPNORM3          ; YES. JUST RETURN.
        tst     FPACC1MN         ; IS THE NUMBER ALREADY NORMALIZED?
        bmi     FPNORM3          ; YES. JUST RETURN..
FPNORM1: ldd    FPACC1MN+1       ; GET THE LOWER 16 BITS OF THE MANTISSA.
FPNORM2: dec    FPACC1EX         ; DECREMENT THE EXPONENT FOR EACH SHIFT.
        beq     FPNORM4          ; EXPONENT WENT TO 0. UNDERFLOW.
        lsld                     ; SHIFT THE LOWER 16 BITS.
        rol     FPACC1MN         ; ROTATE THE UPPER 8 BITS. NUMBER NORMALIZED?
        bpl     FPNORM2          ; NO. KEEP SHIFTING TO THE LEFT.
        std     FPACC1MN+1       ; PUT THE LOWER 16 BITS BACK INTO FPACC1.
FPNORM3: clc                     ; SHOW NO ERRORS.
        rts                      ; YES. RETURN.
FPNORM4: sec                     ; FLAG ERROR.
        rts                      ; RETURN.
;
CHCK0:  equ     *                ; CHECKS FOR ZERO IN FPACC POINTED TO BY X.
        pshb                     ; SAVE D.
        psha
        ldd     0,x              ; GET FPACC EXPONENT & HIGH 8 BITS.
        bne     CHCK01           ; NOT ZERO. RETURN.
        ldd     2,x              ; CHECK LOWER 16 BITS.
CHCK01: pula                     ; RESTORE D.
        pulb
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
        ldx     #FPACC1EX        ; POINT TO FPACC1
        jsr     CHCK0            ; CHECK TO SEE IF FPACC1 IS ZERO.
        beq     FPMULT3          ; IT IS. ANSWER IS 0.
        ldx     #FPACC2EX        ; POINT TO FPACC2.
        jsr     CHCK0            ; IS IT 0?
        bne     FPMULT4          ; NO. CONTINUE.
        clra                     ; CLEAR D.
        clrb
        std     FPACC1EX         ; MAKE FPACC1 0.
        std     FPACC1MN+1
        bra     FPMULT3          ; RETURN.
FPMULT4: ldaa   MANTSGN1         ; GET FPACC1 EXPONENT.
        eora    MANTSGN2         ; SET THE SIGN OF THE RESULT.
        staa    MANTSGN1         ; SAVE THE SIGN OF THE RESULT.
        ldaa    FPACC1EX         ; GET FPACC1 EXPONENT.
        adda    FPACC2EX         ; ADD IT TO FPACC2 EXPONENT.
        bpl     FPMULT1          ; IF RESULT IS MINUS AND
        bcc     FPMULT2          ; THE CARRY IS SET THEN:
FPMULT5: ldaa   #OVFERR          ; OVERFLOW ERROR.
        sec                      ; SET ERROR FLAG.
        bra     FPMULT6          ; RETURN.
FPMULT1: bcs    FPMULT2          ; IF RESULT IS PLUS & THE CARRY IS SET THEN ALL OK.
        ldaa    #UNFERR          ; ELSE UNDERFLOW ERROR OCCURED.
        sec                      ; FLAG ERROR.
        bra     FPMULT6          ; RETURN.
FPMULT2: adda   #$80             ; ADD 128 BIAS BACK IN THAT WE LOST.
        staa    FPACC1EX         ; SAVE THE NEW EXPONENT.
        jsr     UMULT            ; GO MULTIPLY THE "INTEGER" MANTISSAS.
FPMULT3: tst    FPACC1EX         ; WAS THERE AN OVERFLOW ERROR FROM ROUNDING?
        beq     FPMULT5          ; YES. RETURN ERROR.
        clc                      ; SHOW NO ERRORS.
FPMULT6: jsr    PULFPAC2         ; RESTORE FPACC2.
        rts
;
;
UMULT:  equ     *
        ldx     #0
        pshx                     ; CREATE PARTIAL PRODUCT REGISTER AND COUNTER.
        pshx
        tsx                      ; POINT TO THE VARIABLES.
        ldaa    #24              ; SET COUNT TO THE NUMBER OF BITS.
        staa    0,x
UMULT1: ldaa    FPACC2MN+2       ; GET THE L.S. BYTE OF THE MULTIPLIER.
        lsra                     ; PUT L.S. BIT IN CARRY.
        bcc     UMULT2           ; IF CARRY CLEAR, DON'T ADD MULTIPLICAND TO P.P.
        ldd     FPACC1MN+1       ; GET MULTIPLICAND L.S. 16 BITS.
        addd    2,x              ; ADD TO PARTIAL PRODUCT.
        std     2,x              ; SAVE IN P.P.
        ldaa    FPACC1MN         ; GET UPPER 8 BITS OF MULTIPLICAND.
        adca    1,x              ; ADD IT W/ CARRY TO P.P.
        staa    1,x              ; SAVE TO PARTIAL PRODUCT.
UMULT2: ror     1,x              ; ROTATE PARTIAL PRODUCT TO THE RIGHT.
        ror     2,x
        ror     3,x
        ror     FPACC2MN         ; SHIFT THE MULTIPLIER TO THE RIGHT 1 BIT.
        ror     FPACC2MN+1
        ror     FPACC2MN+2
        dec     0,x              ; DONE YET?
        bne     UMULT1           ; NO. KEEP GOING.
        tst     1,x              ; DOES PARTIAL PRODUCT NEED TO BE NORMALIZED?
        bmi     UMULT3           ; NO. GET ANSWER & RETURN.
        lsl     FPACC2MN         ; GET BIT THAT WAS SHIFTED OUT OF P.P REGISTER.
        rol     3,x              ; PUT IT BACK INTO THE PARTIAL PRODUCT.
        rol     2,x
        rol     1,x
        dec     FPACC1EX         ; FIX EXPONENT.
UMULT3: tst     FPACC2MN         ; DO WE NEED TO ROUND THE PARTIAL PRODUCT?
        bpl     UMULT4           ; NO. JUST RETURN.
        ldd     2,x              ; YES. GET THE LEAST SIGNIFIGANT 16 BITS.
        addd    #1               ; ADD 1.
        std     2,x              ; SAVE RESULT.
        ldaa    1,x              ; PROPIGATE THROUGH.
        adca    #0
        staa    1,x
        bcc     UMULT4           ; IF CARRY CLEAR ALL IS OK.
        ror     1,x              ; IF NOT OVERFLOW. ROTATE CARRY INTO P.P.
        ror     2,x
        ror     3,x
        inc     FPACC1EX         ; UP THE EXPONENT.
UMULT4: ins                      ; TAKE COUNTER OFF STACK.
        pulx                     ; GET M.S. 16 BITS OF PARTIAL PRODUCT.
        stx     FPACC1MN         ; PUT IT IN FPACC1.
        pula                     ; GET L.S. 8 BITS OF PARTIAL PRODUCT.
        staa    FPACC1MN+2       ; PUT IT IN FPACC1.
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
        ldx     #FPACC2EX        ; POINT TO FPACC2
        jsr     CHCK0            ; IS IT ZERO?
        bne     FLTADD1          ; NO. GO CHECK FOR 0 IN FPACC1.
FLTADD6: clc                     ; NO ERRORS.
FLTADD10: jsr   PULFPAC2         ; RESTORE FPACC2.
        rts                      ; ANSWER IN FPACC1. RETURN.
FLTADD1: ldx    #FPACC1EX        ; POINT TO FPACC1.
        jsr     CHCK0            ; IS IT ZERO?
        bne     FLTADD2          ; NO. GO ADD THE NUMBER.
FLTADD4: ldd    FPACC2EX         ; ANSWER IS IN FPACC2. MOVE IT INTO FPACC1.
        std     FPACC1EX
        ldd     FPACC2MN+1       ; MOVE LOWER 16 BITS OF MANTISSA.
        std     FPACC1MN+1
        ldaa    MANTSGN2         ; MOVE FPACC2 MANTISSA SIGN INTO FPACC1.
        staa    MANTSGN1
        bra     FLTADD6          ; RETURN.
FLTADD2: ldaa   FPACC1EX         ; GET FPACC1 EXPONENT.
        cmpa    FPACC2EX         ; ARE THE EXPONENTS THE SAME?
        beq     FLTADD7          ; YES. GO ADD THE MANTISSA'S.
        suba    FPACC2EX         ; NO. FPACC1EX-FPACC2EX. IS FPACC1 > FPACC2?
        bpl     FLTADD3          ; YES. GO CHECK RANGE.
        nega                     ; NO. FPACC1 < FPACC2. MAKE DIFFERENCE POSITIVE.
        cmpa    #23              ; ARE THE NUMBERS WITHIN RANGE?
        bhi     FLTADD4          ; NO. FPACC2 IS LARGER. GO MOVE IT INTO FPACC1.
        tab                      ; PUT DIFFERENCE IN B.
        addb    FPACC1EX         ; CORRECT FPACC1 EXPONENT.
        stab    FPACC1EX         ; SAVE THE RESULT.
        ldx     #FPACC1MN        ; POINT TO FPACC1 MANTISSA.
        bra     FLTADD5          ; GO DENORMALIZE FPACC1 FOR THE ADD.
FLTADD3: cmpa   #23              ; FPACC1 > FPACC2. ARE THE NUMBERS WITHIN RANGE?
        bhi     FLTADD6          ; NO. ANSWER ALREADY IN FPACC1. JUST RETURN.
        ldx     #FPACC2MN        ; POINT TO THE MANTISSA TO DENORMALIZE.
FLTADD5: lsr    0,x              ; SHIFT THE FIRST BYTE OF THE MANTISSA.
        ror     1,x              ; THE SECOND.
        ror     2,x              ; AND THE THIRD.
        deca                     ; DONE YET?
        bne     FLTADD5          ; NO. KEEP SHIFTING.
FLTADD7: ldaa   MANTSGN1         ; GET FPACC1 MANTISSA SIGN.
        cmpa    MANTSGN2         ; ARE THE SIGNS THE SAME?
        beq     FLTADD11         ; YES. JUST GO ADD THE TWO MANTISSAS.
        tst     MANTSGN1         ; NO. IS FPACC1 THE NEGATIVE NUMBER?
        bpl     FLTADD8          ; NO. GO DO FPACC1-FPACC2.
        ldx     FPACC2MN         ; YES. EXCHANGE FPACC1 & FPACC2 BEFORE THE SUB.
        pshx                     ; SAVE IT.
        ldx     FPACC1MN         ; GET PART OF FPACC1.
        stx     FPACC2MN         ; PUT IT IN FPACC2.
        pulx                     ; GET SAVED PORTION OF FPACC2
        stx     FPACC1MN         ; PUT IT IN FPACC1.
        ldx     FPACC2MN+2       ; GET LOWER 8 BITS & SIGN OF FPACC2.
        pshx                     ; SAVE IT.
        ldx     FPACC1MN+2       ; GET LOWER 8 BITS & SIGN OF FPACC1.
        stx     FPACC2MN+2       ; PUT IT IN FPACC2.
        pulx                     ; GET SAVED PART OF FPACC2.
        stx     FPACC1MN+2       ; PUT IT IN FPACC1.
FLTADD8: ldd    FPACC1MN+1       ; GET LOWER 16 BITS OF FPACC1.
        subd    FPACC2MN+1       ; SUBTRACT LOWER 16 BITS OF FPACC2.
        std     FPACC1MN+1       ; SAVE RESULT.
        ldaa    FPACC1MN         ; GET HIGH 8 BITS OF FPACC1 MANTISSA.
        sbca    FPACC2MN         ; SUBTRACT HIGH 8 BITS OF FPACC2.
        staa    FPACC1MN         ; SAVE THE RESULT. IS THE RESULT NEGATIVE?
        bcc     FLTADD9          ; NO. GO NORMALIZE THE RESULT.
        ldaa    FPACC1MN         ; YES. NEGATE THE MANTISSA.
        coma
        psha                     ; SAVE THE RESULT.
        ldd     FPACC1MN+1       ; GET LOWER 16 BITS.
        comb                     ; FORM THE ONE'S COMPLEMENT.
        coma
        addd    #1               ; FORM THE TWO'S COMPLEMENT.
        std     FPACC1MN+1       ; SAVE THE RESULT.
        pula                     ; GET UPPER 8 BITS BACK.
        adca    #0               ; ADD IN POSSIBLE CARRY.
        staa    FPACC1MN         ; SAVE RESULT.
        ldaa    #$FF             ; SHOW THAT FPACC1 IS NEGATIVE.
        staa    MANTSGN1
FLTADD9: jsr    FPNORM           ; GO NORMALIZE THE RESULT.
        bcc     FLTADD12         ; EVERYTHING'S OK SO RETURN.
        ldaa    #UNFERR          ; UNDERFLOW OCCURED DURING NORMALIZATION.
        sec                      ; FLAG ERROR.
        jmp     FLTADD10         ; RETURN.
FLTADD12: jmp   FLTADD6          ; CAN'T BRANCH THAT FAR FROM HERE.
;
FLTADD11: ldd   FPACC1MN+1       ; GET LOWER 16 BITS OF FPACC1.
        addd    FPACC2MN+1       ; ADD IT TO THE LOWER 16 BITS OF FPACC2.
        std     FPACC1MN+1       ; SAVE RESULT IN FPACC1.
        ldaa    FPACC1MN         ; GET UPPER 8 BITS OF FPACC1.
        adca    FPACC2MN         ; ADD IT (WITH CARRY) TO UPPER 8 BITS OF FPACC2.
        staa    FPACC1MN         ; SAVE THE RESULT.
        bcc     FLTADD12         ; NO OVERFLOW SO JUST RETURN.
        ror     FPACC1MN         ; PUT THE CARRY INTO THE MANTISSA.
        ror     FPACC1MN+1       ; PROPIGATE THROUGH MANTISSA.
        ror     FPACC1MN+2
        inc     FPACC1EX         ; UP THE MANTISSA BY 1.
        bne     FLTADD12         ; EVERYTHING'S OK JUST RETURN.
        ldaa    #OVFERR          ; RESULT WAS TOO LARGE. OVERFLOW.
        sec                      ; FLAG ERROR.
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
FLTSUB1: ldaa   MANTSGN2         ; GET FPACC2 MANTISSA SIGN.
        eora    #$FF             ; INVERT THE SIGN.
        staa    MANTSGN2         ; PUT BACK.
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
        ldx     #FPACC2EX        ; POINT TO FPACC2.
        jsr     CHCK0            ; IS THE DIVISOR 0?
        bne     FLTDIV1          ; NO. GO SEE IF THE DIVIDEND IS ZERO.
        ldaa    #DIV0ERR         ; YES. RETURN A DIVIDE BY ZERO ERROR.
        sec                      ; FLAG ERROR.
        rts                      ; RETURN.
FLTDIV1: ldx    #FPACC1EX        ; POINT TO FPACC1.
        jsr     CHCK0            ; IS THE DIVIDEND 0?
        bne     FLTDIV2          ; NO. GO PERFORM THE DIVIDE.
        clc                      ; YES. ANSWER IS ZERO. NO ERRORS.
        rts                      ; RETURN.
FLTDIV2: jsr    PSHFPAC2         ; SAVE FPACC2.
        ldaa    MANTSGN2         ; GET FPACC2 MANTISSA SIGN.
        eora    MANTSGN1         ; SET THE SIGN OF THE RESULT.
        staa    MANTSGN1         ; SAVE THE RESULT.
        ldx     #0               ; SET UP WORK SPACE ON THE STACK.
        pshx
        pshx
        pshx
        ldaa    #24              ; PUT LOOP COUNT ON STACK.
        psha
        tsx                      ; SET UP POINTER TO WORK SPACE.
        ldd     FPACC1MN         ; COMPARE FPACC1 & FPACC2 MANTISSAS.
        cpd     FPACC2MN         ; ARE THE UPPER 16 BITS THE SAME?
        bne     FLTDIV3          ; NO.
        ldaa    FPACC1MN+2       ; YES. COMPARE THE LOWER 8 BITS.
        cmpa    FPACC2MN+2
FLTDIV3: bhs    FLTDIV4          ; IS FPACC2 MANTISSA > FPACC1 MANTISSA? NO.
        inc     FPACC2EX         ; ADD 1 TO THE EXPONENT TO KEEP NUMBER THE SAME.
;                            DID OVERFLOW OCCUR?
        bne     FLTDIV14         ; NO. GO SHIFT THE MANTISSA RIGHT 1 BIT.
FLTDIV8: ldaa   #OVFERR          ; YES. GET ERROR CODE.
        sec                      ; FLAG ERROR.
FLTDIV6: pulx                    ; REMOVE WORKSPACE FROM STACK.
        pulx
        pulx
        ins
        jsr     PULFPAC2         ; RESTORE FPACC2.
        rts                      ; RETURN.
FLTDIV4: ldd    FPACC1MN+1       ; DO AN INITIAL SUBTRACT IF DIVIDEND MANTISSA IS
        subd    FPACC2MN+1       ; GREATER THAN DIVISOR MANTISSA.
        std     FPACC1MN+1
        ldaa    FPACC1MN
        sbca    FPACC2MN
        staa    FPACC1MN
        dec     0,x              ; SUBTRACT 1 FROM THE LOOP COUNT.
FLTDIV14: lsr   FPACC2MN         ; SHIFT THE DIVISOR TO THE RIGHT 1 BIT.
        ror     FPACC2MN+1
        ror     FPACC2MN+2
        ldaa    FPACC1EX         ; GET FPACC1 EXPONENT.
        ldab    FPACC2EX         ; GET FPACC2 EXPONENT.
        negb                     ; ADD THE TWO'S COMPLEMENT TO SET FLAGS PROPERLY.
        aba
        bmi     FLTDIV5          ; IF RESULT MINUS CHECK CARRY FOR POSS. OVERFLOW.
        bcs     FLTDIV7          ; IF PLUS & CARRY SET ALL IS OK.
        ldaa    #UNFERR          ; IF NOT, UNDERFLOW ERROR.
        bra     FLTDIV6          ; RETURN WITH ERROR.
FLTDIV5: bcs    FLTDIV8          ; IF MINUS & CARRY SET OVERFLOW ERROR.
FLTDIV7: adda   #$81             ; ADD BACK BIAS+1 (THE '1' COMPENSATES FOR ALGOR.)
        staa    FPACC1EX         ; SAVE RESULT.
FLTDIV9: ldd    FPACC1MN         ; SAVE DIVIDEND IN CASE SUBTRACTION DOESN'T GO.
        std     4,x
        ldaa    FPACC1MN+2
        staa    6,x
        ldd     FPACC1MN+1       ; GET LOWER 16 BITS FOR SUBTRACTION.
        subd    FPACC2MN+1
        std     FPACC1MN+1       ; SAVE RESULT.
        ldaa    FPACC1MN         ; GET HIGH 8 BITS.
        sbca    FPACC2MN
        staa    FPACC1MN
        bpl     FLTDIV10         ; SUBTRACTION WENT OK. GO DO SHIFTS.
        ldd     4,x              ; RESTORE OLD DIVIDEND.
        std     FPACC1MN
        ldaa    6,x
        staa    FPACC1MN+2
FLTDIV10: rol   3,x              ; ROTATE CARRY INTO QUOTIENT.
        rol     2,x
        rol     1,x
        lsl     FPACC1MN+2       ; SHIFT DIVIDEND TO LEFT FOR NEXT SUBTRACT.
        rol     FPACC1MN+1
        rol     FPACC1MN
        dec     0,x              ; DONE YET?
        bne     FLTDIV9          ; NO. KEEP GOING.
        com     1,x              ; RESULT MUST BE COMPLEMENTED.
        com     2,x
        com     3,x
        ldd     FPACC1MN+1       ; DO 1 MORE SUBTRACT FOR ROUNDING.
        subd    FPACC2MN+1       ; ( DON'T NEED TO SAVE THE RESULT. )
        ldaa    FPACC1MN
        sbca    FPACC2MN         ; ( NO NEED TO SAVE THE RESULT. )
        ldd     2,x              ; GET LOW 16 BITS.
        bcc     FLTDIV11         ; IF IT DIDNT GO RESULT OK AS IS.
        clc                      ; CLEAR THE CARRY.
        bra     FLTDIV13         ; GO SAVE THE NUMBER.
FLTDIV11: addd  #1               ; ROUND UP BY 1.
FLTDIV13: std   FPACC1MN+1       ; PUT IT IN FPACC1.
        ldaa    1,x              ; GET HIGH 8 BITS.
        adca    #0
        staa    FPACC1MN         ; SAVE RESULT.
        bcc     FLTDIV12         ; IF CARRY CLEAR ANSWER OK.
        ror     FPACC1MN         ; IF NOT OVERFLOW. ROTATE CARRY IN.
        ror     FPACC1MN+1
        ror     FPACC1MN+2
FLTDIV12: clc                    ; NO ERRORS.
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
        pshx                     ; SAVE THE POINTER TO THE STRING BUFFER.
        ldx     #FPACC1EX        ; POINT TO FPACC1.
        jsr     CHCK0            ; IS FPACC1 0?
        bne     FLTASC1          ; NO. GO CONVERT THE NUMBER.
        pulx                     ; RESTORE POINTER.
        ldd     #$3000           ; GET ASCII CHARACTER + TERMINATING BYTE.
        std     0,x              ; PUT IT IN THE BUFFER.
        rts                      ; RETURN.
FLTASC1: ldx    FPACC1EX         ; SAVE FPACC1.
        pshx
        ldx     FPACC1MN+1
        pshx
        ldaa    MANTSGN1
        psha
        jsr     PSHFPAC2         ; SAVE FPACC2.
        ldx     #0
        pshx                     ; ALLOCATE LOCALS.
        pshx
        pshx                     ; SAVE SPACE FOR STRING BUFFER POINTER.
        tsy                      ; POINT TO LOCALS.
        ldx     15,y             ; GET POINTER FROM STACK.
        ldaa    #$20             ; PUT A SPACE IN THE BUFFER IF NUMBER NOT NEGATIVE.
        tst     MANTSGN1         ; IS IT NEGATIVE?
        beq     FLTASC2          ; NO. GO PUT SPACE.
        clr     MANTSGN1         ; MAKE NUMBER POSITIVE FOR REST OF CONVERSION.
        ldaa    #'-'             ; YES. PUT MINUS SIGN IN BUFFER.
FLTASC2: staa   0,x
        inx                      ; POINT TO NEXT LOCATION.
        stx     0,y              ; SAVE POINTER.
FLTASC5: ldx    #N9999999        ; POINT TO CONSTANT 9999999.
        jsr     GETFPAC2         ; GET INTO FPACC2.
        jsr     FLTCMP           ; COMPARE THE NUMBERS. IS FPACC1 > 9999999?
        bhi     FLTASC3          ; YES. GO DIVIDE FPACC1 BY 10.
        ldx     #P9999999        ; POINT TO CONSTANT 999999.9
        jsr     GETFPAC2         ; MOVE IT INTO FPACC2.
        jsr     FLTCMP           ; COMPARE NUMBERS. IS FPACC1 > 999999.9?
        bhi     FLTASC4          ; YES. GO CONTINUE THE CONVERSION.
        dec     2,y              ; DECREMENT THE MULT./DIV. COUNT.
        ldx     #CONST10         ; NO. MULTIPLY BY 10. POINT TO CONSTANT.
FLTASC6: jsr    GETFPAC2         ; MOVE IT INTO FPACC2.
        jsr     FLTMUL
        bra     FLTASC5          ; GO DO COMPARE AGAIN.
FLTASC3: inc    2,y              ; INCREMENT THE MULT./DIV. COUNT.
        ldx     #CONSTP1         ; POINT TO CONSTANT ".1".
        bra     FLTASC6          ; GO DIVIDE FPACC1 BY 10.
FLTASC4: ldx    #CONSTP5         ; POINT TO CONSTANT OF ".5".
        jsr     GETFPAC2         ; MOVE IT INTO FPACC2.
        jsr     FLTADD           ; ADD .5 TO NUMBER IN FPACC1 TO ROUND IT.
        ldab    FPACC1EX         ; GET FPACC1 EXPONENT.
        subb    #$81             ; TAKE OUT BIAS +1.
        negb                     ; MAKE IT NEGATIVE.
        addb    #23              ; ADD IN THE NUMBER OF MANTISSA BITS -1.
        bra     FLTASC17         ; GO CHECK TO SEE IF WE NEED TO SHIFT AT ALL.
FLTASC7: lsr    FPACC1MN         ; SHIFT MANTISSA TO THE RIGHT BY THE RESULT (MAKE
        ror     FPACC1MN+1       ; THE NUMBER AN INTEGER).
        ror     FPACC1MN+2
        decb                     ; DONE SHIFTING?
FLTASC17: bne   FLTASC7          ; NO. KEEP GOING.
        ldaa    #1               ; GET INITIAL VALUE OF "DIGITS AFTER D.P." COUNT.
        staa    3,y              ; INITIALIZE IT.
        ldaa    2,y              ; GET DECIMAL EXPONENT.
        adda    #8               ; ADD THE NUMBER OF DECIMAL +1 TO THE EXPONENT.
;                            WAS THE ORIGINAL NUMBER > 9999999?
        bmi     FLTASC8          ; YES. MUST BE REPRESENTED IN SCIENTIFIC NOTATION.
        cmpa    #8               ; WAS THE ORIGINAL NUMBER < 1?
        bhs     FLTASC8          ; YES. MUST BE REPRESENTED IN SCIENTIFIC NOTATION.
        deca                     ; NO. NUMBER CAN BE REPRESENTED IN 7 DIGITS.
        staa    3,y              ; MAKE THE DECIMAL EXPONENT THE DIGIT COUNT BEFORE
;                            THE DECIMAL POINT.
        ldaa    #2               ; SETUP TO ZERO THE DECIMAL EXPONENT.
FLTASC8: suba   #2               ; SUBTRACT 2 FROM THE DECIMAL EXPONENT.
        staa    2,y              ; SAVE THE DECIMAL EXPONENT.
        tst     3,y              ; DOES THE NUMBER HAVE AN INTEGER PART? (EXP. >0)
        bgt     FLTASC9          ; YES. GO PUT IT OUT.9
        ldaa    #'.'             ; NO. GET DECIMAL POINT.
        ldx     0,y              ; GET POINTER TO BUFFER.
        staa    0,x              ; PUT THE DECIMAL POINT IN THE BUFFER.
        inx                      ; POINT TO NEXT BUFFER LOCATION.
        tst     3,y              ; IS THE DIGIT COUNT TILL EXPONENT =0?
        beq     FLTASC18         ; NO. NUMBER IS <.1
        ldaa    #'0'             ; YES. FORMAT NUMBER AS .0XXXXXXX
        staa    0,x              ; PUT THE 0 IN THE BUFFER.
        inx                      ; POINT TO THE NEXT LOCATION.
FLTASC18: stx   0,y              ; SAVE NEW POINTER VALUE.
FLTASC9: ldx    #DECDIG          ; POINT TO THE TABLE OF DECIMAL DIGITS.
        ldaa    #7               ; INITIALIZE THE THE NUMBER OF DIGITS COUNT.
        staa    5,y
FLTASC10: clr   4,y              ; CLEAR THE DECIMAL DIGIT ACCUMULATOR.
FLTASC11: ldd   FPACC1MN+1       ; GET LOWER 16 BITS OF MANTISSA.
        subd    1,x              ; SUBTRACT LOWER 16 BITS OF CONSTANT.
        std     FPACC1MN+1       ; SAVE RESULT.
        ldaa    FPACC1MN         ; GET UPPER 8 BITS.
        sbca    0,x              ; SUBTRACT UPPER 8 BITS.
        staa    FPACC1MN         ; SAVE RESULT. UNDERFLOW?
        bcs     FLTASC12         ; YES. GO ADD DECIMAL NUMBER BACK IN.
        inc     4,y              ; ADD 1 TO DECIMAL NUMBER.
        bra     FLTASC11         ; TRY ANOTHER SUBTRACTION.
FLTASC12: ldd   FPACC1MN+1       ; GET FPACC1 MANTISSA LOW 16 BITS.
        addd    1,x              ; ADD LOW 16 BITS BACK IN.
        std     FPACC1MN+1       ; SAVE THE RESULT.
        ldaa    FPACC1MN         ; GET HIGH 8 BITS.
        adca    0,x              ; ADD IN HIGH 8 BITS OF CONSTANT.
        staa    FPACC1MN         ; SAVE RESULT.
        ldaa    4,y              ; GET DIGIT.
        adda    #$30             ; MAKE IT ASCII.
        pshx                     ; SAVE POINTER TO CONSTANTS.
        ldx     0,y              ; GET POINTER TO BUFFER.
        staa    0,x              ; PUT DIGIT IN BUFFER.
        inx                      ; POINT TO NEXT BUFFER LOCATION.
        dec     3,y              ; SHOULD WE PUT A DECIMAL POINT IN THE BUFFER YET?
        bne     FLTASC16         ; NO. CONTINUE THE CONVERSION.
        ldaa    #'.'             ; YES. GET DECIMAL POINT.
        staa    0,x              ; PUT IT IN THE BUFFER.
        inx                      ; POINT TO THE NEXT BUFFER LOCATION.
FLTASC16: stx   0,y              ; SAVE UPDATED POINTER.
        pulx                     ; RESTORE POINTER TO CONSTANTS.
        inx                      ; POINT TO NEXT CONSTANT.
        inx
        inx
        dec     5,y              ; DONE YET?
        bne     FLTASC10         ; NO. CONTINUE CONVERSION OF "MANTISSA".
        ldx     0,y              ; YES. POINT TO BUFFER STRING BUFFER.
FLTASC13: dex                    ; POINT TO LAST CHARACTER PUT IN THE BUFFER.
        ldaa    0,x              ; GET IT.
        cmpa    #$30             ; WAS IT AN ASCII 0?
        beq     FLTASC13         ; YES. REMOVE TRAILING ZEROS.
        inx                      ; POINT TO NEXT AVAILABLE LOCATION IN BUFFER.
        ldab    2,y              ; DO WE NEED TO PUT OUT AN EXPONENT?
        beq     FLTASC15         ; NO. WE'RE DONE.
        ldaa    #'E'             ; YES. PUT AN 'E' IN THE BUFFER.
        staa    0,x
        inx                      ; POINT TO NEXT BUFFER LOCATION.
        ldaa    #'+'             ; ASSUME EXPONENT IS POSITIVE.
        staa    0,x              ; PUT PLUS SIGN IN THE BUFFER.
        tstb                     ; IS IT REALLY MINUS?
        bpl     FLTASC14         ; NO. IS'S OK AS IS.
        negb                     ; YES. MAKE IT POSITIVE.
        ldaa    #'-'             ; PUT THE MINUS SIGN IN THE BUFFER.
        staa    0,x
FLTASC14: inx                    ; POINT TO NEXT BUFFER LOCATION.
        stx     0,y              ; SAVE POINTER TO STRING BUFFER.
        clra                     ; SET UP FOR DIVIDE.
        ldx     #10              ; DIVIDE DECIMAL EXPONENT BY 10.
        idiv
        pshb                     ; SAVE REMAINDER.
        xgdx                     ; PUT QUOTIENT IN D.
        addb    #$30             ; MAKE IT ASCII.
        ldx     0,y              ; GET POINTER.
        stab    0,x              ; PUT NUMBER IN BUFFER.
        inx                      ; POINT TO NEXT LOCATION.
        pulb                     ; GET SECOND DIGIT.
        addb    #$30             ; MAKE IT ASCII.
        stab    0,x              ; PUT IT IN THE BUFFER.
        inx                      ; POINT TO NEXT LOCATION.
FLTASC15: clr   0,x              ; TERMINATE STRING WITH A ZERO BYTE.
        pulx                     ; CLEAR LOCALS FROM STACK.
        pulx
        pulx
        jsr     PULFPAC2         ; RESTORE FPACC2.
        pula
        staa    MANTSGN1
        pulx                     ; RESTORE FPACC1.
        stx     FPACC1MN+1
        pulx
        stx     FPACC1EX
        pulx                     ; POINT TO THE START OF THE ASCII STRING.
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
        align   2                ; CPU16 INSTRUCTIONS ARE WORD ALIGNED.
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
        tst     MANTSGN1         ; IS FPACC1 NEGATIVE?
        bpl     FLTCMP2          ; NO. CONTINUE WITH COMPARE.
        tst     MANTSGN2         ; IS FPACC2 NEGATIVE?
        bpl     FLTCMP2          ; NO. CONTINUE WITH COMPARE.
        ldd     FPACC2EX         ; YES. BOTH ARE NEGATIVE SO COMPARE MUST BE DONE
        cpd     FPACC1EX         ; BACKWARDS. ARE THEY EQUAL SO FAR?
        bne     FLTCMP1          ; NO. RETURN WITH CONDITION CODES SET.
        ldd     FPACC2MN+1       ; YES. COMPARE LOWER 16 BITS OF MANTISSAS.
        cpd     FPACC1MN+1
FLTCMP1: rts                     ; RETURN WITH CONDITION CODES SET.
FLTCMP2: ldaa   MANTSGN1         ; GET FPACC1 MANTISSA SIGN.
        cmpa    MANTSGN2         ; BOTH POSITIVE?
        bne     FLTCMP1          ; NO. RETURN WITH CONDITION CODES SET.
        ldd     FPACC1EX         ; GET FPACC1 EXPONENT & UPPER 8 BITS OF MANTISSA.
        cpd     FPACC2EX         ; SAME AS FPACC2?
        bne     FLTCMP1          ; NO. RETURN WITH CONDITION CODES SET.
        ldd     FPACC1MN+1       ; GET FPACC1 LOWER 16 BITS OF MANTISSA.
        cpd     FPACC2MN+1       ; COMPARE WITH FPACC2 LOWER 16 BITS OF MANTISSA.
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
        ldx     #FPACC1EX        ; POINT TO FPACC1.
        jsr     CHCK0            ; IS IT ALREADY 0?
        bne     UINTFLT1         ; NO. GO CONVERT.
        rts                      ; YES. JUST RETURN.
UINTFLT1: ldaa  #$98             ; GET BIAS + NUMBER OF BITS IN MANTISSA.
        staa    FPACC1EX         ; INITIALIZE THE EXPONENT.
        jsr     FPNORM           ; GO MAKE IT A NORMALIZED FLOATING POINT VALUE.
        clc                      ; NO ERRORS.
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
        ldd     FPACC1MN+1       ; GET THE LOWER 16 BITS OF FPACC1 MANTISSA.
        psha                     ; SAVE SIGN OF NUMBER.
        bpl     SINTFLT1         ; IF POSITIVE JUST GO CONVERT.
        coma                     ; MAKE POSITIVE.
        comb
        addd    #1               ; TWO'S COMPLEMENT.
        std     FPACC1MN+1       ; PUT IT BACK IN FPACC1 MANTISSA.
SINTFLT1: bsr   UINT2FLT         ; GO CONVERT.
        pula                     ; GET SIGN OF ORIGINAL INTEGER.
        ldab    #$FF             ; GET "MINUS SIGN".
        tsta                     ; WAS THE NUMBER NEGATIVE?
        bpl     SINTFLT2         ; NO. RETURN.
        stab    MANTSGN1         ; YES. SET FPACC1 SIGN BYTE.
SINTFLT2: clc                    ; NO ERRORS.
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
        ldx     #FPACC1EX        ; POINT TO FPACC1.
        jsr     CHCK0            ; IS IT 0?
        beq     FLT2INT3         ; YES. JUST RETURN.
        ldab    FPACC1EX         ; GET FPACC1 EXPONENT.
        cmpb    #$81             ; IS THERE AN INTEGER PART?
        blo     FLT2INT2         ; NO. GO PUT A 0 IN FPACC1.
        tst     MANTSGN1         ; IS THE NUMBER NEGATIVE?
        bmi     FLT2INT1         ; YES. GO CONVERT NEGATIVE NUMBER.
        cmpb    #$90             ; IS THE NUMBER TOO LARGE TO BE MADE AN INTEGER?
        bhi     FLT2INT4         ; YES. RETURN WITH AN ERROR.
        subb    #$98             ; SUBTRACT THE BIAS PLUS THE NUMBER OF BITS.
FLT2INT5: lsr   FPACC1MN         ; MAKE THE NUMBER AN INTEGER.
        ror     FPACC1MN+1
        ror     FPACC1MN+2
        incb                     ; DONE SHIFTING?
        bne     FLT2INT5         ; NO. KEEP GOING.
        clr     FPACC1EX         ; ZERO THE EXPONENT (ALSO CLEARS THE CARRY).
        rts
FLT2INT1: cmpb  #$8F             ; IS THE NUMBER TOO SMALL TO BE MADE AN INTEGER?
        bhi     FLT2INT4         ; YES. RETURN ERROR.
        subb    #$98             ; SUBTRACT BIAS PLUS NUMBER OF BITS.
        bsr     FLT2INT5         ; GO DO SHIFT.
        ldd     FPACC1MN+1       ; GET RESULTING INTEGER.
        coma                     ; MAKE IT NEGATIVE.
        comb
        addd    #1               ; TWO'S COMPLEMENT.
        std     FPACC1MN+1       ; SAVE RESULT.
        clr     MANTSGN1         ; CLEAR MANTISSA SIGN. (ALSO CLEARS THE CARRY)
        rts                      ; RETURN.
FLT2INT4: ldaa  #TOLGSMER        ; NUMBER TOO LARGE OR TOO SMALL TO CONVERT TO INT.
        sec                      ; FLAG ERROR.
        rts                      ; RETURN.
FLT2INT2: ldd   #0
        std     FPACC1EX         ; ZERO FPACC1.
        std     FPACC1MN+1       ; (ALSO CLEARS THE CARRY)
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
        ldx     #FPACC1EX        ; POINT TO FPACC1.
        jsr     CHCK0            ; IS IT ZERO?
        bne     FLTSQR1          ; NO. CHECK FOR NEGATIVE.
        rts                      ; YES. RETURN.
FLTSQR1: tst    MANTSGN1         ; IS THE NUMBER NEGATIVE?
        bpl     FLTSQR2          ; NO. GO TAKE ITS SQUARE ROOT.
        ldaa    #NSQRTERR        ; YES. ERROR.
        sec                      ; FLAG ERROR.
        rts                      ; RETURN.
FLTSQR2: jsr    PSHFPAC2         ; SAVE FPACC2.
        ldaa    #4               ; GET ITERATION LOOP COUNT.
        psha                     ; SAVE IT ON THE STACK.
        ldx     FPACC1MN+1       ; SAVE INITIAL NUMBER.
        pshx
        ldx     FPACC1EX
        pshx
        tsy                      ; POINT TO IT.
        bsr     TFR1TO2          ; TRANSFER FPACC1 TO FPACC2.
        ldaa    FPACC2EX         ; GET FPACC1 EXPONENT.
        suba    #$80             ; REMOVE BIAS FROM EXPONENT.
        inca                     ; COMPENSATE FOR ODD EXPONENTS (GIVES CLOSER GUESS)
        bpl     FLTSQR3          ; IF NUMBER >1 DIVIDE EXPONENT BY 2 & ADD BIAS.
        lsra                     ; IF <1 JUST DIVIDE IT BY 2.
        bra     FLTSQR4          ; GO CALCULATE THE SQUARE ROOT.
FLTSQR3: lsra                    ; DIVIDE EXPONENT BY 2.
        adda    #$80             ; ADD BIAS BACK IN.
FLTSQR4: staa   FPACC2EX         ; SAVE EXPONENT/2.
FLTSQR5: jsr    FLTDIV           ; DIVIDE THE ORIGINAL NUMBER BY THE GUESS.
        jsr     FLTADD           ; ADD THE "GUESS" TO THE QUOTIENT.
        dec     FPACC1EX         ; DIVIDE THE RESULT BY 2 TO PRODUCE A NEW GUESS.
        bsr     TFR1TO2          ; PUT THE NEW GUESS INTO FPACC2.
        ldd     0,y              ; GET THE ORIGINAL NUMBER.
        std     FPACC1EX         ; PUT IT BACK IN FPACC1.
        ldd     2,y              ; GET MANTISSA LOWER 16 BITS.
        std     FPACC1MN+1
        dec     4,y              ; BEEN THROUGH THE LOOP 4 TIMES?
        bne     FLTSQR5          ; NO. KEEP GOING.
        ldd     FPACC2EX         ; THE FINAL GUESS IS THE ANSWER.
        std     FPACC1EX         ; PUT IT IN FPACC1.
        ldd     FPACC2MN+1
        std     FPACC1MN+1
        pulx                     ; GET RID OF ORIGINAL NUMBER.
        pulx
        ins                      ; GET RID OF LOOP COUNT VARIABLE.
        jsr     PULFPAC2         ; RESTORE FPACC2.
        clc                      ; NO ERRORS.
        rts
;
;
TFR1TO2: equ    *
        ldd     FPACC1EX         ; GET FPACC1 EXPONENT & HIGH 8 BIT OF MANTISSA.
        std     FPACC2EX         ; PUT IT IN FPACC2.
        ldd     FPACC1MN+1       ; GET FPACC1 LOW 16 BITS OF MANTISSA.
        std     FPACC2MN+1       ; PUT IT IN FPACC2.
        ldaa    MANTSGN1         ; TRANSFER THE SIGN.
        staa    MANTSGN2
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
        pshb                     ; SAVE THE QUAD COUNT.
        psha                     ; SAVE THE SINE/COSINE FLAG.
        jsr     DEG2RAD          ; CONVERT DEGREES TO RADIANS.
        pula                     ; RESTORE THE SINE/COSINE FLAG.
FLTSIN1: jsr    SINCOS           ; GO GET THE SINE OF THE ANGLE.
        pula                     ; RESTORE THE QUAD COUNT.
        cmpa    #2               ; WAS THE ANGLE IN QUADS 1 OR 2?
        bls     FLTSIN2          ; YES. SIGN OF THE ANSWER IS OK.
        com     MANTSGN1         ; NO. SINE IN QUADS 3 & 4 IS NEGATIVE.
FLTSIN2: clc                     ; SHOW NO ERRORS.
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
        pshb                     ; SAVE THE QUAD COUNT.
        psha                     ; SAVE THE SINE/COSINE FLAG.
        jsr     DEG2RAD          ; CONVERT TO RADIANS.
        pula                     ; RESTORE THE SINE/COSINE FLAG.
        eora    #$01             ; COMPLIMENT 90'S COPMLIMENT FLAG FOR COSINE.
        jsr     SINCOS           ; GO GET THE COSINE OF THE ANGLE.
        pula                     ; RESTORE THE QUAD COUNT.
        cmpa    #1               ; WAS THE ORIGINAL ANGLE IN QUAD 1?
        beq     FLTCOS1          ; YES. SIGN IS OK.
        cmpa    #4               ; WAS IT IN QUAD 4?
        beq     FLTCOS1          ; YES. SIGN IS OK.
        com     MANTSGN1         ; NO. COSINE IS NEGATIVE IN QUADS 2 & 3.
FLTCOS1: jmp    FLTSIN2          ; FLAG NO ERRORS, RESTORE FPACC2, & RETURN.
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
        psha                     ; SAVE SINE/COSINE FLAG ON STACK.
        ldx     FPACC1MN+1       ; SAVE THE VALUE OF THE ANGLE.
        pshx
        ldx     FPACC1EX
        pshx
        ldaa    MANTSGN1
        psha
        ldx     #SINFACT         ; POINT TO THE FACTORIAL TABLE.
        pshx                     ; SAVE POINTER TO THE SINE FACTORIAL TABLE.
        pshx                     ; JUST ALLOCATE ANOTHER LOCAL (VALUE NOT IMPORTANT)
        ldaa    #$4              ; GET INITIAL LOOP COUNT.
        psha                     ; SAVE AS LOCAL ON STACK
        tsy                      ; POINT TO LOCALS.
        jsr     TFR1TO2          ; TRANSFER FPACC1 TO FPACC2.
        jsr     FLTMUL           ; GET X^2 IN FPACC1.
        tst     10,y             ; ARE WE DOING THE SINE?
        beq     SINCOS7          ; YES. GO DO IT.
        ldx     #COSFACT         ; NO. GET POINTER TO COSINE FACTORIAL TABLE.
        stx     1,y              ; SAVE IT.
        jsr     TFR1TO2          ; COPY X^2 INTO FPACC2.
        bra     SINCOS4          ; GENERATE EVEN POWERS OF "X" FOR COSINE.
SINCOS7: jsr    EXG1AND2         ; PUT X^2 IN FPACC2 & X IN FPACC1.
SINCOS1: jsr    FLTMUL           ; CREATE X^3,5,7,9 OR X^2,4,6,8.
SINCOS4: ldx    FPACC1MN+1       ; SAVE EACH ONE ON THE STACK.
        pshx
        ldx     FPACC1EX
        pshx
        ldaa    MANTSGN1
        psha                     ; SAVE THE MANTISSA SIGN.
        dec     0,y              ; HAVE WE GENERATED ALL THE POWERS YET?
        bne     SINCOS1          ; NO. GO DO SOME MORE.
        ldaa    #$4              ; SET UP LOOP COUNT.
        staa    0,y
        tsx                      ; POINT TO POWERS ON THE STACK.
SINCOS2: stx    3,y              ; SAVE THE POINTER.
        ldx     1,y              ; GET THE POINTER TO THE FACTORIAL CONSTANTS.
        jsr     GETFPAC2         ; PUT THE NUMBER IN FPACC2.
        inx                      ; POINT TO THE NEXT CONSTANT.
        inx
        inx
        inx
        stx     1,y              ; SAVE THE POINTER.
        ldx     3,y              ; GET POINTER TO POWERS.
        ldaa    0,x              ; GET NUMBER SIGN.
        staa    MANTSGN1         ; PUT IN FPACC1 MANTISSA SIGN.
        ldd     1,x              ; GET LOWER 16-BITS OF THE MANTISSA.
        std     FPACC1EX         ; PUT IN FPACC1 MANTISSA.
        ldd     3,x              ; GET HIGH 8 BITS OF THE MANTISSA & EXPONENT.
        std     FPACC1MN+1       ; PUT IT IN FPACC1 EXPONENT & MANTISSA.
        jsr     FLTMUL           ; MULTIPLY THE TWO.
        ldx     3,y              ; GET POINTER TO POWERS BACK.
        ldd     FPACC1MN+1       ; SAVE RESULT WHERE THE POWER OF X WAS.
        std     3,x
        ldd     FPACC1EX
        std     1,x
        ldaa    MANTSGN1         ; SAVE SIGN.
        staa    0,x
        inx                      ; POINT TO THE NEXT POWER.
        inx
        inx
        inx
        inx
        dec     0,y              ; DONE?
        bne     SINCOS2          ; NO. GO DO ANOTHER MULTIPLICATION.
        ldaa    #$3              ; GET LOOP COUNT.
        staa    0,y              ; SAVE IT.
SINCOS3: ldx    3,y              ; POINT TO RESULTS ON THE STACK.
        dex                      ; POINT TO PREVIOUS RESULT.
        dex
        dex
        dex
        dex
        stx     3,y              ; SAVE THE NEW POINTER.
        ldaa    0,x              ; GET NUMBERS SIGN.
        staa    MANTSGN2         ; PUT IT IN FPACC2.
        ldd     1,x              ; GET LOW 16 BITS OF THE MANTISSA.
        std     FPACC2EX         ; PUT IN FPACC2.
        ldd     3,x              ; GET HIGH 8 BIT & EXPONENT.
        std     FPACC2MN+1       ; PUT IN FPACC2.
        jsr     FLTADD           ; GO ADD THE TWO NUMBERS.
        dec     0,y              ; DONE?
        bne     SINCOS3          ; NO. GO ADD THE NEXT TERM IN.
        tst     10,y             ; ARE WE DOING THE SINE?
        beq     SINCOS5          ; YES. GO PUT THE ORIGINAL ANGLE INTO FPACC2.
        ldx     #ONE             ; NO. FOR COSINE PUT THE CONSTANT 1 INTO FPACC2.
        jsr     GETFPAC2
        bra     SINCOS6          ; GO ADD IT TO THE SUM OF THE TERMS.
SINCOS5: ldaa   5,y              ; GET THE VALUE OF THE ORIGINAL ANGLE.
        staa    MANTSGN2         ; PUT IT IN FPACC2.
        ldd     6,y
        std     FPACC2EX
        ldd     8,y
        std     FPACC2MN+1
SINCOS6: jsr    FLTADD           ; GO ADD IT TO THE SUM OF THE TERMS.
        tsx                      ; NOW CLEAN UP THE STACK.
        xgdx                     ; PUT STACK IN D.
        addd    #31              ; CLEAR ALL THE TERMS & TEMPS OFF THE STACK.
        xgdx
        txs                      ; UPDATE THE STACK POINTER.
        rts                      ; RETURN.
;
;
ANGRED: equ     *
        clra                     ; INITIALIZE THE 45'S COMPLIMENT FLAG.
        psha                     ; PUT IT ON THE STACK.
        inca                     ; INITIALIZE THE QUAD COUNT TO 1.
        psha                     ; PUT IT ON THE STACK.
        tsy                      ; POINT TO IT.
        ldx     #THREE60         ; POINT TO THE CONSTANT 360.
        jsr     GETFPAC2         ; GET IT INTO FPACC.
        tst     MANTSGN1         ; IS THE INPUT ANGLE NEGATIVE:
        bpl     ANGRED1          ; NO. SKIP THE ADD.
        jsr     FLTADD           ; YES. MAKE THE ANGLE POSITIVE BY ADDING 360 DEG.
ANGRED1: dec    FPACC2EX         ; MAKE THE CONSTANT IN FPACC2 90 DEGREES.
        dec     FPACC2EX
ANGRED2: jsr    FLTCMP           ; IS THE ANGLE LESS THAN 90 DEGREES ALREADY?
        bls     ANGRED3          ; YES. RETURN WITH QUAD COUNT.
        jsr     FLTSUB           ; NO. REDUCE ANGLE BY 90 DEGREES.
        inc     0,y              ; INCREMENT THE QUAD COUNT.
        bra     ANGRED2          ; GO SEE IF IT'S LESS THAN 90 NOW.
ANGRED3: ldaa   0,y              ; GET THE QUAD COUNT.
        cmpa    #1               ; WAS THE ORIGINAL ANGLE IN QUAD 1?
        beq     ANGRED4          ; YES. COMPUTE TRIG FUNCTION AS IS.
        cmpa    #3               ; NO. WAS THE ORIGINAL ANGLE IN QUAD 3?
        beq     ANGRED4          ; YES. COMPUTE THE TRIG FUNCTION AS IF IN QUAD 1.
        ldaa    #$FF             ; NO. MUST COMPUTE THE TRIG FUNCTION OF THE 90'S
        staa    MANTSGN1         ; COMPLIMENT ANGLE.
        jsr     FLTADD           ; ADD 90 DEGREES TO THE NEGATED ANGLE.
ANGRED4: dec    FPACC2EX         ; MAKE THE ANGLE IN FPACC2 45 DEGREES.
        jsr     FLTCMP           ; IS THE ANGLE < 45 DEGREES?
        bls     ANGRED5          ; YES. IT'S OK AS IT IS.
        inc     FPACC2EX         ; NO. MUST GET THE 90'S COMPLIMENT.
        ldaa    #$FF             ; MAKE FPACC1 NEGATIVE.
        staa    MANTSGN1
        jsr     FLTADD           ; GET THE 90'S COMPLIMENT.
        inc     1,y              ; SET THE FLAG.
ANGRED5: pulb                    ; GET THE QUAD COUNT.
        pula                     ; GET THE COMPLIMENT FLAG.
        rts                      ; RETURN WITH THE QUAD COUNT & COMPLIMENT FLAG.
;
;
EXG1AND2: equ   *
        ldd     FPACC1EX
        ldx     FPACC2EX
        std     FPACC2EX
        stx     FPACC1EX
        ldd     FPACC1MN+1
        ldx     FPACC2MN+1
        std     FPACC2MN+1
        stx     FPACC1MN+1
        ldaa    MANTSGN1
        ldab    MANTSGN2
        staa    MANTSGN2
        stab    MANTSGN1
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
        ldaa    #TAN90ERR        ; GET ERROR CODE IN A.
FLTTAN1: jsr    PULFPAC2         ; RESTORE FPACC2.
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
DEG2RAD1: jsr   GETFPAC2         ; PUT IT INTO FPACC2.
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
;         PULX                GET THE RETURN ADDRESS OFF OF THE STACK.
;         PSHX                ALLOCATE FOUR BYTES OF STACK SPACE.
;         PSHX
;         XGDX                PUT THE RETURN ADDRESS IN D.
;         TSX                 POINT TO THE STORAGE AREA.
;         PSHB                PUT THE RETURN ADDRESS BACK ON THE STACK.
;         PSHA
;         JMP    PUTFPAC2     GO PUT FPACC2 ON THE STACK & RETURN.
        ais     #-4              ; ROOM FOR FPACC2 UNDER THE RETURN FRAME.
        tsx                      ; POINT TO THE ROOM; THE FRAME IS 4 ABOVE.
        ldd     4,x              ; MOVE THE FRAME'S CCR WORD DOWN.
        std     0,x
        ldd     6,x              ; AND ITS PC WORD.
        std     2,x
        aix     #4               ; POINT TO THE STORAGE AREA.
        jmp     PUTFPAC2         ; GO PUT FPACC2 ON THE STACK & RETURN.
;
;
PULFPAC2: equ   *
;         TSX                 POINT TO THE RETURN ADDRESS.
;         INX                 POINT TO THE SAVED NUMBER.
;         INX
;         JSR    GETFPAC2     RESTORE FPACC2.
;         PULX                GET THE RETURN ADDRESS OFF THE STACK.
;         INS                 REMOVE THE NUMBER FROM THE STACK.
;         INS
;         INS
;         INS
;         JMP    0,X          RETURN.
        tsx                      ; POINT TO THE RETURN FRAME.
        aix     #4               ; POINT TO THE SAVED NUMBER.
        jsr     GETFPAC2         ; RESTORE FPACC2.
        tsx                      ; POINT TO THE RETURN FRAME.
        lde     2,x              ; MOVE ITS PC WORD UP OVER THE NUMBER,
        ste     6,x              ; IN E TO KEEP D AND THE CARRY.
        lde     0,x              ; AND ITS CCR WORD.
        ste     4,x
        ais     #4               ; REMOVE THE NUMBER FROM THE STACK.
        rts                      ; RETURN.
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
        clr     MANTSGN1         ; SET UP FOR POSITIVE NUMBER.
        tstb                     ; IS NUMBER NEGATIVE?
        bpl     GETFP11          ; NO. LEAVE SIGN ALONE.
        com     MANTSGN1         ; YES. SET SIGN TO NEGATIVE.
GETFP11: orab   #$80             ; RESTORE MOST SIGNIFICANT BIT IN MANTISSA.
GETFP12: std    FPACC1EX         ; PUT IN FPACC1.
        ldd     2,x              ; GET LOW 16-BITS OF THE MANTISSA.
        std     FPACC1MN+1       ; PUT IN FPACC1.
        rts                      ; RETURN.
;
;
GETFPAC2: equ   *
        ldd     0,x              ; GET THE EXPONENT & HIGH BYTE OF THE MANTISSA,
        beq     GETFP22          ; IF NUMBER IS 0, SKIP SETTING THE MS BIT.
        clr     MANTSGN2         ; SET UP FOR POSITIVE NUMBER.
        tstb                     ; IS NUMBER NEGATIVE?
        bpl     GETFP21          ; NO. LEAVE SIGN ALONE.
        com     MANTSGN2         ; YES. SET SIGN TO NEGATIVE.
GETFP21: orab   #$80             ; RESTORE MOST SIGNIFICANT BIT IN MANTISSA.
GETFP22: std    FPACC2EX         ; PUT IN FPACC1.
        ldd     2,x              ; GET LOW 16-BITS OF THE MANTISSA.
        std     FPACC2MN+1       ; PUT IN FPACC1.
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
        ldd     FPACC1EX         ; GET FPACC1 EXPONENT & UPPER 8 BITS OF MANT.
        tst     MANTSGN1         ; IS THE NUMBER NEGATIVE?
        bmi     PUTFP11          ; YES.  LEAVE THE M.S. BIT SET.
        andb    #$7F             ; NO.  CLEAR THE M.S. BIT.
PUTFP11: std    0,x              ; SAVE IT IN MEMORY
        ldd     FPACC1MN+1       ; GET L.S. 16 BITS OF THE MANTISSA.
        std     2,x
        rts
;
;
PUTFPAC2: equ   *
        ldd     FPACC2EX         ; GET FPACC1 EXPONENT & UPPER 8 BITS OF MANT.
        tst     MANTSGN2         ; IS THE NUMBER NEGATIVE?
        bmi     PUTFP21          ; YES.  LEAVE THE M.S. BIT SET.
        andb    #$7F             ; NO.  CLEAR THE M.S. BIT.
PUTFP21: std    0,x              ; SAVE IT IN MEMORY
        ldd     FPACC2MN+1       ; GET L.S. 16 BITS OF THE MANTISSA.
        std     2,x
        rts
