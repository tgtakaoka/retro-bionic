;;; -*- mode: asm; mode: flyspell-prog; -*-
;;; The MC6839 floating-point ROM rewritten in places for the HD6309,
;;; from ../mc6809/mc6839.inc: FMUL multiplies by 16-bit words with MULD,
;;; FDIV divides a byte at a time with DIVQ, DENORM and FPMOVE are
;;; faster. Results are the MC6839's bit for bit, in emulation or native
;;; mode; W is not preserved, and a call takes up to 5 more bytes of stack.
;;; It no longer fits in 8K.
;;;
;;; The MC6839 floating-point ROM: Motorola's 6809 floating-point
;;; package of 1980, put in the public domain by Motorola in 1988,
;;; converted from the original sources (github.com/brouhaha/fp09) to
;;; this assembler's syntax so that it assembles to the bytes of the
;;; 1982 ROM, revision 2. The macros are expanded, the structured
;;; IF/ELSE/ENDIF, WHILE/ENDWH and REPEAT/UNTIL macros are branches to
;;; generated labels with the macro call as a comment, ">" keeps the
;;; 16-bit offsets the original assembler gave forward and external
;;; references, and names two modules define get the module's name.
;;; Besides the header's revision and copyright year, the 1982 ROM
;;; differs from the sources in FRMSQT.SA: FREM normalizes by LNORM
;;; instead of NORMQK, and FSQRT halves the exponent by ASRA instead
;;; of LSRA. VALID in UTIL.SA, cut off in the sources, ends as the ROM
;;; does.
;;;
;;; The package is position independent and keeps no data outside the
;;; caller's stack: FPREG, the register call, at +$3D and FPSTAK, the
;;; stack call, at +$3F, as in the ROM.

;;; EQUATES.SA
; TTL **** 6809 FLOATING POINT - COPYRIGHT(C) MOTOROLA 1980

;
;**********************************************************************
;
;    G L O B A L  E Q U A T E S
;
;        THESE ARE THE GLOBAL EQUATES FOR THE 6809 FP PACKAGE
;
;*********************************************************************
;
; BIT VALUES
;
BIT0:   equ     1
BIT1:   equ     2
BIT2:   equ     4
BIT3:   equ     8
BIT4:   equ     16
BIT5:   equ     32
BIT6:   equ     64
BIT7:   equ     128
BIT8:   equ     256
BIT9:   equ     512
BIT10:  equ     1024
BIT11:  equ     2048
BIT12:  equ     4096
BIT13:  equ     8192
BIT14:  equ     16384
BIT15:  equ     32768
;
; CONDITION CODE BITS
;   USED IN ORCC TO SET A CC BIT
;
N:      equ     BIT3
Z:      equ     BIT2
V:      equ     BIT1
C:      equ     BIT0
;
; CONDITION CODE BIT MASKS
;    USED IN ANDCC TO CLEAR SINGLE BITS
;
NN:     equ     $F7
NZ:     equ     $FB
NV:     equ     $FD
NC:     equ     $FE
;
;
;
;      STACK FRAME EQUATES
;
;
;                             INITIALIZED BY:
FUNCT:  equ     0                ; IREG/ISTACK
PTOS:   equ     FUNCT+1          ; IREG/ISTACK
PFPCB:  equ     PTOS+2           ; IREG/ISTACK
RPREC:  equ     PFPCB+2          ; IREG/ISTACK
TSTAT:  equ     RPREC+1          ; IREG/ISTACK = 0
TPARAM: equ     TSTAT+2          ; IREG/ISTACK
STIKY:  equ     TPARAM+2         ; ****************************************
RESULT: equ     STIKY+1          ; * EVERYTHING FROM STICKY TO TYPE1 IS ***
SIGNR:  equ     RESULT           ; * ZEROED BY ISTACK/IREG              ***
EXPR:   equ     RESULT+1
FRACTR: equ     EXPR+2
TYPER:  equ     FRACTR+9
ARG2:   equ     TYPER+1          ; SET BY GETARG
SIGN2:  equ     ARG2
EXP2:   equ     ARG2+1
FRACT2: equ     EXP2+2
TYPE2:  equ     FRACT2+9
ARG1:   equ     TYPE2+1          ; SET BY GETARG IF DYADIC
SIGN1:  equ     ARG1
EXP1:   equ     ARG1+1
FRACT1: equ     EXP1+2
TYPE1:  equ     FRACT1+9         ; IXIT (0); CHANGED BY GETARG IF DYADIC
;                            *************************************
ARGSIZ: equ     TYPE2-ARG2+1
;
; STACK CALLS
ISTKPC: equ     TYPE1+1          ; USER'S REGISTERS, SAVED BY PSHS
CCREG:  equ     ISTKPC+2
DREG:   equ     CCREG+1
XREG:   equ     DREG+2
YREG:   equ     XREG+2
UREG:   equ     YREG+2
CALLPC: equ     UREG+2
;
; REGISTER CALLS
IREGPC: equ     TYPE1+1          ; USER'S REGISTERS; SAVED BY PSHS
PFPCB2: equ     IREGPC+3
PRESUL: equ     PFPCB2+2
PARG2:  equ     PRESUL+2
PARG1:  equ     PARG2+2
;
; TOTAL SIZE OF STACK FRAME
STKSIZ: equ     CALLPC+2-FUNCT
;
; SIZE OF STACK FRAME FROM IREG OR ISTACK TO BOTTOM
;
FRMSIZ: equ     ISTKPC-FUNCT
;
;
; SIZE OF CALLERS REGS (EXCEPT PC)
;
SIZREG: equ     CALLPC-CCREG
;
; OFFSETS FOR INDIVIDUAL ARGUMENTS ON STACK FRAME
;
SIGN:   equ     0
EXP:    equ     SIGN+1
FRACT:  equ     EXP+2
TYPE:   equ     FRACT+9
;
; ALIASES FOR SOME STACK FRAME ENTRIES
;
P:      equ     TPARAM+1         ; EQUATE USED IN DECBIN
K:      equ     TPARAM+1         ; EQUATE USED IN BINDEC
;
;  ARGUMENT TYPES
;
TYNORM: equ     0
TYZERO: equ     2
TYINF:  equ     4
TYNAN:  equ     6
TYNNRM: equ     8
;
; EXPONENT BIASES
SBIAS:  equ     127              ; SINGLE PRECISION BIAS
DBIAS:  equ     1023             ; DOUBLE PRECISION BIAS
;
; MISCELLANEOUS EQUATES
;
BIGIOP: equ     17               ; MAXIMUM LEGAL IOP NUMBER
POFF:   equ     25               ; OFFSET TO P IN BCD STRING
;
;
;   FPCB REGISTER BYTE EQUATES
;
;
; FPCB REGISTER EQUATES
;
CTL:    equ     0                ; CONTROL REG
ENB:    equ     1                ; ENABLE BYTE
ERR:    equ     2                ; ERROR STATUS BYTE
SS:     equ     3                ; SECONDARY STATUS
; OFFSET OF ADDRESS TO JUMP TO FOR TRAP
TRAPV:  equ     4                ; TRAP VECTOR
;
;
;
; CONTROL BYTE
;
CTLAFF: equ     BIT0             ; AFFINE/PROJECTIVE FLAG
CTLRND: equ     BIT1+BIT2        ; ROUNDING MODE
CTLNRM: equ     BIT3             ; NORMALIZE FLAG
CTLSIZ: equ     BIT5+BIT6+BIT7

;
; ERROR STATUS BYTE
;
ERRIOP: equ     BIT0             ; IOP ERROR
ERROVF: equ     BIT1             ; OVERFLOW ERROR
ERRUNF: equ     BIT2             ; UNDERFLOW ERROR
ERRDZ:  equ     BIT3             ; DIVIDE BY ZERO ERROR
ERRUN:  equ     BIT4             ; UNORDERED COMPARE ERROR
ERRIOV: equ     BIT5             ; INTEGER OVERFLOW ERROR
ERRINX: equ     BIT6             ; INEXACT ERROR
;
; TRAP ENABLE BYTE
;
ENBIOP: equ     BIT0             ; INVALID OPERATION
ENBOVF: equ     BIT1             ; OVERFLOW
ENBUNF: equ     BIT2             ; UNDERFLOW
ENBDZ:  equ     BIT3             ; DIVIDE BY ZERO
ENBUN:  equ     BIT4             ; UNORDERED
ENBIOV: equ     BIT5             ; INTEGER OVERFLOW
ENBINX: equ     BIT6             ; INEXACT
;
; PRECISION MODES IN CONTROL BYTE
;
PRSIN:  equ     00               ; SINGLE
PRDBL:  equ     BIT5             ; DOUBLE
PREXT:  equ     BIT6             ; EXTENDED
PREFS:  equ     BIT5+BIT6        ; EXTENDED FORCE TO SINGLE
PREFD:  equ     BIT7             ; EXTENDED FORCED TO DOUBLE
;
; ROUNDING MODES IN CONTROL BYTE
;
;
RN:     equ     00               ; ROUND TO NEAREST
RZ:     equ     BIT1             ; ROUND TO ZERO
RP:     equ     BIT2             ; ROUND TO PLUS INFINITY
RM:     equ     BIT2+BIT1        ; ROUND TO MINUS INFINITY
;
; CLOSURE MODES IN CONTROL BYTE
;
PROJEC: equ     0                ; PROJECTIVE CLOSURE
AFFINE: equ     BIT0             ; AFFINE CLOSURE
;
; PRECISION INDEXES IN RPREC
;
SIN:    equ     00
DBL:    equ     02
EXT:    equ     04
EFS:    equ     06
EFD:    equ     08
CLRFRC: equ     10               ; (USED BY 'CLRES' FOR ENTIRE FRACTION)
CLRALL: equ     12               ; (USED BY 'CLRES' FOR ENTIRE ARGUMENT)
;
; SECONDARY STATUS  BYTE
;
SSIOP:  equ     BIT0+BIT1+BIT2+BIT3+BIT4
;
;
;     FUNCTION CODE EQUATES
;
;     BIT 7 = 1 = MIXED SIZE ARGUMENTS (MOV,CMP)
;     BIT 6 = 1 = TRAP ON UNORDERED COMPARE
;     BIT5-BIT0 = FUNCTION NUMBER
;
;
MIXED:  equ     BIT7
TONUN:  equ     BIT6             ; TRAP ON UNORDERED
;
;
FCADD:  equ     0
FCSUB:  equ     FCADD+2
FCMUL:  equ     FCSUB+2
FCDIV:  equ     FCMUL+2
FCREM:  equ     FCDIV+2
FCCMP:  equ     FCREM+2+MIXED
FCTCMP: equ     FCREM+4+MIXED+TONUN
FCPCMP: equ     FCREM+6+MIXED
FCTPCM: equ     FCREM+8+MIXED+TONUN
FCSQRT: equ     FCREM+10
FCINT:  equ     FCSQRT+2
FCFIXS: equ     FCINT+2
FCFIXD: equ     FCFIXS+2
FCMOV:  equ     FCFIXD+2+MIXED
FCBNDC: equ     FCFIXD+4
FCAB:   equ     FCBNDC+2
FCNEG:  equ     FCAB+2
;
;    THE FOLLOWING OPCODES DO NOT GO THROUGH
;  A JUMP-ADDRESS TABLE.
;       NOTE: THE 'FCAB' AND 'FCNEG' WILL
;  NOT EVEN GO THROUGH THE DISPATCH ROUTINE.
;
FCNOJP: equ     FCNEG+2          ; MARKS OPCODES WITHOUT TABLES
;
FCDCBN: equ     FCNOJP
FCFLTS: equ     FCDCBN+2
FCFLTD: equ     FCFLTS+2
;
; MAX ALLOWABLE OPCODE
;
FCMAX:  equ     FCFLTD
;
;
; EXPONENT EQUATES
;
; MAXIMUM EXPONENTS
;
SMAXEX: equ     $0080            ; SINGLE
DMAXEX: equ     $0400            ; DOUBLE
EMAXEX: equ     $3FFF            ; EXTENDED
;
; MINIMUM EXPONENTS
;
SMINEX: equ     $FF81            ; SINGLE
DMINEX: equ     $FC01            ; DOUBLE
EMINEX: equ     $C000            ; EXTENDED
;
INFEX:  equ     $7FFF            ; INFINITE EXPONENT
ZEROEX: equ     $8000            ; ZERO EXPONENT INTERNAL FORMAT
;
;
; INS AND OUTS BCD ARRAY EQUATES
;
SE:     equ     0                ; SIGN EXPONENT
SF:     equ     5                ; SIGN FRACTION
EXPDIG: equ     4                ; NO. OF BCD DIGITS IN EXPONENT
SIGDIG: equ     19               ; NO. OF BCD DIGITS IN FRACTION
DECEXP: equ     1                ; START OF BCD EXPONENT
DECSIG: equ     6                ; START OF BCD FRACTION
;
MAXP:   equ     19               ; MAXIMUM VALUE FOR P ON DECBIN( INS )
MAXK:   equ     17               ; MAXIMUM VALUE FOR K ON BINDEC( OUTS )
;
; SIZES OF STACK FRAME ENTITIES
;
FRACSZ: equ     72               ; NO. OF BITS IN FRACTION
EXPSIZ: equ     16               ; NO. OF BITS IN EXPONENT
;
; BOOLEAN EQUATES
;
TRUE:   equ     00
FALSE:  equ     $FF
;
;


;;; FRNBAK.SA
;
; COPYRIGHT (C) MOTOROLA 1980.
;
;
;*****************************************************************
;
;  F R N B A K
;
;  FRONT AND BACK END PROCESSOR. THIS BLOCK OF CODE CONTAINS ALL
;  THE FRONT AND BACK END PROCESSING FOR ALL THE FUNCTIONS.
;  IT INITIALIZES THE STACK FRAME, LOADS THE ARGUMENTS,
;  CALLS THE OPERATIONS, CHECKS FOR TRAPS, RETURNS THE RESULT
;  AND CLOSES THE STACK FRAME. FOR STACK CALLS, IT ALSO
;  MANIPULATES THE STACK.
;
;  TWO TYPES OF CALLS TO THE FP PACKAGE EXIST: STACK
;  CALLS AND REGISTER CALLS. EACH HAS A UNIQUE ENTRY
;  POINT.
;
;
;    LBSR  FPREG         REGISTER CALL
;    FCB   OPCODE
;
;        OR
;
;    LBSR FPSTAK         STACK CALL
;    FCB  OPCODE
;
;
;  MAJOR REVISIONS:
;
;      REVISER            DATE        REASON
;    JOEL BONEY          2-29-80      ORIGINAL
;    JOEL BONEY          4-21-80      SINGLE ENTRY POINTS
;    JOEL BONEY          7-02-80      REDUCE SIZE
;    JOEL BONEY          7-25-80      INCLUDE TPARAM IN IREG/ISTACK
;                                     CALLS
;    JOEL BONEY          7-29-80      INCLUDE HEADER AND COPYRIGHT
;    JOEL BONEY          8-20-80      IMPROVE PERFORMANCE
;    JOEL BONEY         12-08-80      UPDATE HEADER
;
;****************************************************************
;
;  LINKING LOADER DEFINITIONS
;
;
;******************************************************************
;
;**************************************************************
;**************************************************************
;
; HERE IS THE EQUATE FOR THE START OF THE ROM
; NOTE: THIS EQUATE SHOULD ALWAYS BE THE FIRST
; BYTE IN THIS MODULE!!!!!!!!!!!!!!!!!!!!!!!!
;
ROMSTR: equ     *
;
;****************************************************************
;
; H E A D E R
;
;    THIS HEADER IS COMPATABLE WITH OS9-1 AND IS THOUGHT
;    TO CONTAIN SUFFICIENT INFORMATION TO BE USED IN
;    OTHER ROM-LINK SCHEMES.
;
; START OF STANDARD HEADER
        fdb     $87CD            ; SYNC BYTES
        fdb     ROMEND-ROMSTR    ; MODULE SIZE
        fdb     NAME-ROMSTR      ; OFFSET TO NAME
        fcb     $B1              ; MULTI-MODULE,6809 OBJECT CODE
        fcb     $82              ; SHAREABLE, REV. 2
; ODD VERTICLE PARITY OF 8 BYTES ABOVE
        fcb     $86^((ROMEND-ROMSTR)>>8)^((ROMEND-ROMSTR)&$FF)^((NAME-ROMSTR)>>8)^((NAME-ROMSTR)&$FF)
; END OF STANDARD HEADER
; START OF MULTIMODULE INTERNAL ROUTINE DEFN'S
        fcb     2                ; 2 ENTRIES
ENTRY1: equ     *
        fcc     /RE/             ; NAME=REG
        fcb     $80+'G'
        fdb     FPREG-ROMSTR     ; OFFSET TO ENTRY
        fdb     0                ; AMOUNT OF PERM STORAGE
        fdb     155+5            ; MAX STACK SIZE
ENTRY2: equ     *
        fcc     /STA/            ; NAME = STAK
        fcb     $80+'K'
        fdb     FPSTAK-ROMSTR    ; OFFSET TO ENTRY
        fdb     0                ; PERMANENT STORAGE
        fdb     185+5            ; MAX STACK SIZE
; START OF MULTIMODULE EXTERNAL REFS
        fcb     0                ; NO EXTERNAL REFS
;
;******** END OF OS9-1 TYPE HEADER ***********************
;
; MAIN MODULE NAME
NAME:   fcc     /FPO/            ; 'FPO9'
        fcb     $80+'9'
;
; KEEP THE COURTS HAPPY; PUT A COPYRIGHT MESSAGE IN
; HUMAN READABLE MACHINE FORM.
;
        fcc     /COPYRIGHT (C) MOTOROLA 1982/
;
; MAIN JUMP TABLE
;
FPREG:  bra     REGST            ; GO TO REGISTER CALL
FPSTAK: bra     STKST            ; GO TO STACK CALL
;
;***********************************************************
;   END OF ALL HEADER INFO  ********************************
;***********************************************************
;
;**************************************************************
;*************************************************************
;
;  ENTRY POINTS FOR FUNCTIONS
;
;  ALL CALLS TO THE FP PACKAGE COME THRU THIS FUNCTION
;  SELECT ROUTINE. TWO TYPES OF CALLS EXIST: STACK
;  CALLS AND REGISTER CALLS.
;
;*********************************************************
;********************************************************
;*********************************************************
;********************************************************
;
;  REGISTER CALL ENTRY POINT
;
;  FORM OF CALL:
;     LBSR FPREG
;     FCB  OPCODE
;
;*********************************************************
;
REGST:  equ     *                ; FPREG JUMPS TO HERE
        pshs    u,y,x,d,cc       ; PUSH CALLER'S REGS
        leax    >REGJT,pcr       ; GET PTR TO REGISTER JUMP TABLE
        bra     MUTENT           ; JOIN MUTUAL ENTRY
;
;**********************************************************
;
;  STACK CALL ENTRY POINT
;
;  FORM OF CALL:
;    LBSR FPSTAK
;    FCB  OPCODE
;
;*********************************************************
;
STKST:  equ     *                ; FPSTAK JUMPS TO HERE
        pshs    u,y,x,d,cc       ; PUSH CALLER'S REGS
        leax    >STAKJT,pcr      ; GET PTR TO STACK ENTRY JUMP TABLE
;
;  MUTUAL ENTRY CODE. X CONTAINS THE ADDRESS OF THE
;  JUMP TABLE TO USE AND U CONTAINS A PTR TO THE
;  PROPER STACK FRAME INIT ROUTINE
;
;  ON THE JUMP TO THE FUNCTION,  Y CONTAINS A PTR TO
;  THE ADDRESS JUST ABOVE THE ^FPCB ON THE STACK IFF
;  THE CALL IS A STACK CALL. THRU OUT THE DOCMENTATION
;  THIS POINTER IS REFERED TO AS '^TOS' OR 'PTOS'.
;
;
MUTENT: equ     *
        ldy     SIZREG,s         ; GET PTR TO CALLER'S PC
        ldb     ,y               ; GET OPCODE
        andb    #$3F             ; ISOLATE OPCODE INDEX
        cmpb    #FCMAX           ; IF B,GT,#FCMAX  IF OPCODE IS ILLEGAL
        ble     EI0001
        ldb     #FCMAX+2         ; SUPPLY DUMMY OPCODE
EI0001:                          ; ENDIF
        ldd     b,x              ; GET OFFSET FROM JUMP TABLE
        leax    d,x              ; ADDR OF ROUTINE IS NOW IN X
        lda     ,y+              ; GET OPCODE AGAIN AND BUMP RETURN PC
        sty     SIZREG,s         ; STORE RETURN PC
        leay    SIZREG+4,s       ; GET ^TOS FOR STACK CALLS
        jmp     ,x               ; GO TO ROUTINE
;
;
; REGISTER CALL JUMP TABLE
;   TABLE MUST CONTAIN RELATIVE ADDRESSES TO THE START
;   OF THE TABLE.
;
REGJT:  equ     *
        fdb     RDYAD-REGJT      ; ADD
        fdb     RDYAD-REGJT      ; SUB
        fdb     RDYAD-REGJT      ; MUL
        fdb     RDYAD-REGJT      ; DIV
        fdb     RDYAD-REGJT      ; REM
        fdb     RFPCMP-REGJT     ; COMPARE
        fdb     RFPCMP-REGJT     ; TRAPPING COMPARE
        fdb     RFPPCM-REGJT     ; PREDICATE COMPARE
        fdb     RFPPCM-REGJT     ; TRAPPING PREDICATE COMPARE
        fdb     MONAD-REGJT      ; SQRT
        fdb     MONAD-REGJT      ; INT
        fdb     RFPFXS-REGJT     ; FIXS
        fdb     RFPFXD-REGJT     ; FIXD
        fdb     RFPMOV-REGJT     ; MOV
        fdb     RFPBD-REGJT      ; BINDEC
        fdb     MONAD-REGJT      ; AB
        fdb     MONAD-REGJT      ; NEG
        fdb     RFPDB-REGJT      ; DECBIN
        fdb     RFPFLS-REGJT     ; FLTS
        fdb     RFPFLD-REGJT     ; FLTD
        fdb     BADCAL-REGJT     ; BAD CALL EXIT
;
;
;  STACK CALL JUMP TABLE. ALL ENTRIES IN THIS TABLE MUST
;  BE RELATIVE TO THE START OF THE TABLE
;
STAKJT: equ     *
        fdb     SDYAD-STAKJT     ; ADD
        fdb     SDYAD-STAKJT     ; SUB
        fdb     SDYAD-STAKJT     ; MUL
        fdb     SDYAD-STAKJT     ; DIV
        fdb     SDYAD-STAKJT     ; REM
        fdb     SFPCMP-STAKJT    ; COMPARE
        fdb     SFPCMP-STAKJT    ; TRAPPING COMPARE
        fdb     SFPCMP-STAKJT    ; PREDICATE COMPARE
        fdb     SFPCMP-STAKJT    ; TRAPPING PREDICATE COMPARE
        fdb     SMON-STAKJT      ; SQRT
        fdb     SMON-STAKJT      ; INTEGER PART
        fdb     SFPFXS-STAKJT    ; FIXS
        fdb     SFPFXD-STAKJT    ; FIXD
        fdb     SFPMOV-STAKJT    ; MOVE
        fdb     SFPBD-STAKJT     ; BINDEC
        fdb     SMON-STAKJT      ; AB
        fdb     SMON-STAKJT      ; NEG
        fdb     SFPDB-STAKJT     ; DECBIN
        fdb     SFPFLS-STAKJT    ; FLTS
        fdb     SFPFLD-STAKJT    ; FLTD
        fdb     BADCAL-STAKJT    ; BAD CALL EXIT
;
;***********************************************************
;
;
;
;    LOCAL MACROS AND REGISTER LIST DEFINITIONS
;
;
;
;**************************************************************
;
; REGISTER LIST DEFINITIONS
;
;
;**************
;
; UP
;
;  LOCAL MACRO TO MOVE THE RETURN PC UP THE STACK N BYTES,
;  RESTORE THE CALLER'S REGISTERS,FIX THE STACK POINTER
;  AND RETURN TO THE ORIGINAL CALLER. N MUST BE GE 2.
;
;
; THIS USE TO BE AN IN LINE MACRO EXPANSION, BUT IT WAS
; CONVERTED TO A BRANCH TO COMMON CODE FOR BYTE EFFICIENCY.
;
;
;  COMMON EXIT PROCESSING WHEN A STACK SHOULD BE MOVED
;  UP N BYTES. THIS COMMON CODE IS ENTERED BY THE 'UP'
;  MACRO
;
;  B REGISTER CONTAINS 'N' ON ENTRY
;  S POINTS TO BOTTOM OF USER REGISTERS
;
;
DO_UP:  equ     *
        leay    SIZREG,s         ; GET PTR TO PC ON STACK
        leau    b,y              ; GET PTR TO WHERE WE WANT TO MOVE PC TO
; MOVD (,Y),(,U)  MOVE PC UP STACK
        ldd     ,y
        std     ,u
        stu     ,y               ; STORE NEW SP WHERE PC USE TO BE
        puls    u,y,x,d,cc       ; RESTORE ALL REGS EXCEPT PC
        lds     ,s               ; GET NEW SP (WHICH POINTS TO RETURN ADDRESS)
        rts
;
;*************
;
;
; DOWN
;
;  LOCAL MACRO TO MOVE CALLER'S REGS DOWN THE STACK
;  N BYTES
;  CALCULATES THE PROPER ^TOS AND LEAVES IT IN THE Y REG.
;
;
;
;******************************
;
; SUBROUTINE TO MOVE THE REGISTERS DOWN THE STACK 'B' BYTES.
;
; ON ENTRY B CONTAINS THE NUMBER OF BYTES TO MOVE DOWN
;
; ON EXIT ALL REGISTERS ARE RESTORED (INCLUDING Y)
;
DWNSUB: equ     *
        negb                     ; MOVE SP DOWN B LOCATIONS
        leas    b,s
        pshs    a,x,y            ; PUSH SOME REGS
        leax    5,s              ; X NOW PTS TO DESTINATION
        negb                     ; MAKE B POSITIVE AGAIN
        addb    #5
        leay    b,s              ; Y NOW PTS TO SOURCE
        ldb     #SIZREG+4        ; MOVE ALL REGS AND BOTH PC'S
DWNLOP: equ     *
; MOVA (,Y+),(,X+)  MOVE 1 BYTE
        lda     ,y+
        sta     ,x+
        decb
        bne     DWNLOP
        puls    a,x,y,pc         ; PULL REGS AND RETURN
;*************************************************************
;
;
;   REGISTER CALLS
;
;
;  FOR MOST REGISTER CALLS THE INCOMMING REGISTERS LOOK LIKE:
;    U = ^ARG1
;    Y = ^ARG2
;    X = ^RESULT
;    D = ^FPCB
;
;  FOR MONADIC CALLS ARG2 IS THE SINGLE ARGUMENT, HENCE U IS
;  A DON'T CARE.
;
;  FOR MOVES THE REGISTERS ARE DEFINED AS:
;    U = PARAMETER WORD
;    Y = ^ARG2
;    X = ^RESULT
;    D = ^FPCB
;
;  FOR COMPARES THE REGISTERS ARE DEFINED AS:
;    U = ^ARG1
;    Y = ^ARG2
;    X = PARAMETER WORD
;    D = ^FPCB
;
;
;  FOR FLOAT TO BCD AND BCD TO FLOAT SEE THE ROUTINE
;  HEADER FOR ARGUMENT DETAILS.
;
;
;  BY THE TIME THE PROGRAM ACTUALLY GETS TO HERE THE REGISTERS
;  LISTED ABOVE ARE DESTROYED. HENCE, THE SUBROUTINES MUST
;  GET THE REGISTER VALUES FROM THE STACK FRAME WHERE THEY
;  ARE SAVED.
;
;  ON ENTRY THE U REGISTER CONTAINS THE ADDRESS OF 'ISTACK'.
;  THIS WAS DONE TO REDUCE THE SIZE OF THE NUMEROUS LBSR ISTACK'S.
;
;  ALL REGISTER ARE RESTORED ON EXIT.
;
;*************************************************************
;
;*************** MONADIC CALLS **********************************
;
;
;
;  INTEGER PART, SQUARE ROOT, ABSOLUTE VALUE, NEGATE AND
;  SOME MOVES.
;
;
MONAD:  equ     *
        lbsr    IREG             ; INIT STACK FOR REG CALL
        bra     RMON             ; GO JOIN MUTUAL PROCESSING
;
;****************** DYADIC CALLS ****************************
;
;  REGISTER CALL
;
;  ADD SUB MUL DIV REM
;
;
;  THIS CODE IS USED BY THE FOLLOWING DYADIC REGISTER CALLS:
;       ADD, SUB, MUL, DIV, REM
;
RDYAD:  equ     *
        lbsr    IREG             ; GO INIT STACK FRAME
        ldy     PARG1,u          ; GETARG(PARG1,^ARG1)
        leax    ARG1,u
        clrb                     ; ARGUMENT 1 FLAG
        lbsr    GETARG
        bcc     RDYXIT           ; TRAPPING NAN ABORT
;
;  ENTER HERE FOR MONADIC CALLS:
;    SQRT, INT
;
RMON:   equ     *
        ldb     #1               ; ARGUMENT 2 FLAG
        ldy     PARG2,u          ; GETARG(PARG2,^ARG2)
        leax    ARG2,u
        lbsr    GETARG
;
; ENTER HERE FROM MOVE
;
IMOV:   equ     *
        bcc     RDYXIT           ; TRAPPING NAN ABORT
;
; ENTER HERE FOR INTEGER TO FLOAT
; ENTER HERE FOR DECIMAL BCD TO FLOAT
;
IFLOAT: equ     *
        lbsr    DISPAT           ; GO DO FUNCTION
SKIPFN: equ     *                ; ENTER HERE TO SKIP CALL TO FUNCTION
        lbsr    TRAP             ; TRAPS?
; IFCC CS  IF WE SHOULD RETURN RESULT THEN
        bcc     EI0002
        ldx     PRESUL,u         ; MOVERESULT(PRESUL)
        lbsr    MOVRSL
EI0002:                          ; ENDIF
RDYXIT: equ     *
        lbsr    CLSTAK           ; CLOSE STACK
; BAD CALL ABORT.
;   HERE WHEN CALLING OPCODE WAS ILLEGAL. JUST EXIT
BADCAL: equ     *
        puls    u,y,x,d,cc,pc
;
;*****************
;
; GET1 - GETARG1(PARG1,^ARG1)
;
; LOCAL SUBROUTINE FOR REGISTER CALLS.
; ON EXIT C IS SET IF TRAPPING NAN
;
;*****************
;
GET1:   equ     *
        ldy     PARG1,u          ; GETARG(PARG1,^ARG1)
        leax    ARG1,u
        clrb                     ; ARGUMENT 1 FLAG
        bra     GT2OUT           ; GO EXIT
;
;*****************
;
; GET2 - GETARG2(PARG2,^ARG2) FOR MOST FUNCTIONS
; GET2M - GETARG2(SOURCE,^ARG2) FOR MOVES ONLY
;
; LOCAL SUBROUTINE FOR REGISTER CALLS.
; ON EXIT C IS SET IF TRAPPING NAN
;
;*****************
;
GET2:   equ     *
        ldb     #1               ; ARGUMENT 2 FLAG (USUALLY)
; ENTER HERE TO GET ARG2 (SOURCE) FOR MOVES
GET2M:  equ     *
        ldy     PARG2,u          ; GETARG(PARG2,^ARG2)
        leax    ARG2,u
GT2OUT: equ     *
        lbsr    GETARG
        rts
;**************** NON PREDICATE COMPARES ************************
;
;
;  REGISTER CALL
;
;  FOR COMPARES THE REGISTERS ARE DEFINED AS:
;    U = ^ARG1
;    Y = ^ARG2
;    X = PARAMETER WORD
;    D = ^FPCB
;
;
RFPCMP: equ     *
        clrb                     ; B = 0 = NO PREDICATE
        bra     PCMPMT           ; GO JOIN MUTUAL REGISTER COMPARE
;
;***************** PREDICATE COMPARES ****************************
;
;
;  REGISTER CALL
;
RFPPCM: equ     *
        ldb     #1               ; B = 1 = PREDICATE FLAG
;
;  MUTUAL PROCESSING FOR ALL REGISTER CALL COMPARES
;     B = 1 = IFF PREDICATE COMPARE; ELSE B = 0
;
PCMPMT: equ     *
        ldx     XREG-CCREG,s     ; GET PARAMETER WORD
        lbsr    IREG             ; GO INIT STACK FRAME
        pshs    b                ; SAVE PREDICATE COMPARE FLAG
        bsr     GET1             ; GETARG(PARG1,^ARG1)
        bcc     PCMXIT           ; TRAPPING NAN ABORT
        bsr     GET2             ; GETARG(PARG2,^ARG2)
        bcc     PCMXIT           ; TRAPPING NAN ABORT
        lbsr    DISPAT           ; GO DO FUNCTION
        lbsr    TRAP             ; TRAPS?
; IFCC CS  IF WE SHOULD RETURN RESULT THEN
        bcc     EI0003
        tst     ,s               ; IFTST (,S),NE,#0  IF PREDICATE COMPARE
        beq     EI0004
        tst     FRACTR,u         ; IFTST (FRACTR,U),EQ,#0  IF PREDICATE IS TRUE THEN
        bne     EI0005
; BSETA Z,(CCREG,U)  SET Z BIT
        lda     CCREG,u
        ora     #(Z)
        sta     CCREG,u
        bra     EI0006           ; ELSE
EI0005:
; BCLRA NZ,(CCREG,U)  CLEAR Z BIT
        lda     CCREG,u
        anda    #(-(NZ)-1)&$FF
        sta     CCREG,u
EI0006:                          ; ENDIF
EI0004:                          ; ENDIF
EI0003:                          ; ENDIF
PCMXIT: equ     *
        bra     RDYXIT           ; CLOSE STACK AND EXIT
;
;
;
;************ FLOAT TO 32 BIT INTEGER *********************
;
; RFPFXD
;
; REGISTER CALL
;
;
RFPFXD: equ     *
        ldb     #1               ; B = 1 = 32 BIT RESULT
        bra     FXSCOM
;
;
;************* FLOAT TO 16 BIT INTEGER ******************************
;
; RFPFXS
;
; REGISTER CALL
;
RFPFXS: equ     *
        clrb                     ; B = 0 = 16 BIT RESULT
;
;  COMMON CODE FOR REGISTER 'FIXES'
;   A = FUNCTION CODE
;   B = 0 = 16 BIT RESULT
;   B NE 0 = 32 BIT RESULT
;
FXSCOM: equ     *
        lbsr    IREG             ; GO INIT STACK FRAME
        pshs    b                ; SAVE RESULT SIZE FLAG
        bsr     GET2             ; GETARG(PARG2,^ARG2)
        bcc     FXSXIT           ; TRAPPING NAN AORT
        lbsr    DISPAT           ; GO DO 'FIX'
        lbsr    TRAP             ; TRAPS
; IFCC CS  IF WE SHOULD RETURN RESULT THEN
        bcc     EI0007
        ldx     PRESUL,u
; MOVD (FRACTR,U),(,X)  MOVE 16 BITS OF RESULT
        ldd     FRACTR,u
        std     ,x
        tst     ,s               ; IFTST (,S),NE,#0  IF 32 BIT RESULT
        beq     EI0008
; MOVD (FRACTR+2,U),(2,X)  MOVE LS BYTES OF RESULT
        ldd     FRACTR+2,u
        std     2,x
EI0008:                          ; ENDIF
EI0007:                          ; ENDIF
FXSXIT: equ     *
        bra     RDYXIT           ; CLOSE STACK AND EXIT
;
;************** 32 BIT INTEGER TO FLOAT **************************
;
; RFPFLD
;
; REGISTER CALL
;
RFPFLD: equ     *
        lbsr    IREG             ; INIT STACK FOR REGISTER CALLS
        ldy     YREG,u           ; GET PTR TO INTEGER
; MOVD (,Y),(FRACT2,U)  MOVE INTEGER TO ARG2
        ldd     ,y
        std     FRACT2,u
; MOVD (2,Y),(FRACT2+2,U)
        ldd     2,y
        std     FRACT2+2,u
; IFCC EQ  IF LS BYTES EQUAL
        bne     EI0009
        ldd     ,y               ; SEE IF MS BYTES ARE TOO (SET Z BIT ACCORDINGLY)
EI0009:                          ; ENDIF
        bra     FLSCOM           ; GO JOIN MUTUAL PROCESSING
;
;*************** 16 BIT INTEGER TO FLOAT ************************
;
; RFPFLS
;
; REGISTER CALL
;
RFPFLS: equ     *
        lbsr    IREG             ; INIT STACK FRAME FOR REGISTER CALL
        ldy     YREG,u           ; GET PTR TO INTEGER
; MOVD (,Y),(FRACT2,U)  MOVE 16 BIT INTEGER TO ARG2
        ldd     ,y
        std     FRACT2,u
;
; COMMON ENTRY FOR 16,32 BIT INTEGER TO FLOAT STACK CALLS
;   ON ENTRY Z = 1 IFF INTEGER IS ZERO
;
FLSCOM: equ     *
; IFCC EQ  IF NOT ZERO THEN
        bne     EI0010
; MOVA #TYZERO,(TYPE2,U)  TYPE := ZERO
        lda     #TYZERO
        sta     TYPE2,u
EI0010:                          ; ENDIF
        lbra    IFLOAT           ; GO JOIN MUTUAL PROCESSING
;
;
;************* MOVE ARG2 TO RESULT **********************************
;
; RFPMOV
;
;  U = PARAMETER WORD
;  Y = ^ARG2
;  X = ^RESULT
;  D = ^FPCB
;
;  REGISTER CALL
;
;  IF THE PRECISION OF THE SOURCE = THE PRECISION OF
;  THE DESTINATION, THEN DON'T BUILD THE STACK FRAME
;  OR CALL THE DISPATCH ROUTINE. HANDLE THE WHOLE
;  CALL HERE.
;
;
RFPMOV: equ     *
        ldd     UREG-CCREG,s     ; RESTORE PARAMETER WORD
        lbsr    SIZEQ            ; COMPARE PREC(ARG2) WITH PREC(RESULT)
; IFCC EQ  IF PREC(ARG2) = PREC(RESULT) THEN
        bne     EI0011
;   A CONTAINS INDEX (0-4)
        ldx     XREG-CCREG,s     ; RESTORE PTR TO RESULT
        ldy     YREG-CCREG,s     ; RESTORE PTR TO SOURCE
        cmpa    #2               ; IF A,GE,#2  IF EXTENDED THEN
        blt     EI0012
        ldb     8,y
        stb     8,x
        ldb     9,y
        stb     9,x
EI0012:                          ; ENDIF
        cmpa    #1               ; IF A,GE,#1  IF DOUBLE OR EXTENDED
        blt     EI0013
; MOVD (6,Y),(6,X)
        ldd     6,y
        std     6,x
; MOVD (4,Y),(4,X)
        ldd     4,y
        std     4,x
EI0013:                          ; ENDIF
; MOVD (2,Y),(2,X)
        ldd     2,y
        std     2,x
; MOVD (,Y),(,X)
        ldd     ,y
        std     ,x
        puls    u,y,x,d,cc,pc    ; EXIT
        bra     EI0014           ; ELSE {PREC(ARG2)  NE PREC(RESULT)}
EI0011:
        lda     #FCMOV           ; SET FUNCTION CODE
        ldx     UREG-CCREG,s     ; X = PARAMETER WORD
        lbsr    IREG             ; GO INIT STACK FRAME
        clrb                     ; SET TO GET SOURCE (ARG2)
        lbsr    GET2M            ; GET SOURCE
        lbra    IMOV             ; GO JOIN MUTUAL PROC.
EI0014:                          ; ENDIF
;
;
;***** CONVERT DECIMAL BCD STRING TO FLOATING ***********
;
; RFPDB
;
; REGISTER CALL
;
; ON ENTRY:
;   X = ^RESULT
;   D = ^FPCB
;   U = PTR TO INPUT BCD STRING
;
RFPDB:  equ     *
        lbsr    IREG             ; GO INIT STACK FRAME
        ldx     UREG,u           ; GET PTR TO INPUT STRING
        ldb     POFF,x           ; GET P FROM STRING
        stb     P,u              ; PUT IN TPARAM
; MOVY (UREG,U),(FRACT2,U)  DECBIN ONLY GETS PTR TO STRING IN ARG2
        ldy     UREG,u
        sty     FRACT2,u
        lbra    IFLOAT           ; GO DO IT
;
;
;************ CONVERT FLOATING TO BCD STRING ***********************
;
;  RFPBD
;
;  REGISTER CALL
;
;  ON ENTRY:
;     U = K
;     X = ^ TO OUTPUT BCD STRING
;     Y = ^ARG2 (FLOATING)
;     D = ^FPCB
;
RFPBD:  equ     *
        lbsr    IREG             ; INIT STACK FRAME
; MOVD (UREG,U),(TPARAM,U)  STORE K IN STACK FRAME
        ldd     UREG,u
        std     TPARAM,u
; MOVX (XREG,U),(FRACTR,U)  STORE ^ARG2 IN RESULT FRACTION
        ldx     XREG,u
        stx     FRACTR,u
        lbsr    GET2             ; GET ARG2
        bcc     RBDXIT           ; TRAPPING NAN
        lbsr    DISPAT           ; GO TO BINDEC
        lbsr    TRAP             ; CHECK FOR TRAPS (RESULT ALREADY RETURNED)
RBDXIT: equ     *
        lbra    RDYXIT           ; CLOSE STACK AND EXIT
;ZZZZZZZZ
;
;
;*******************************************************************
;*********************
;
;   STACK CALLS
;
;   FOR MOST STACK CALLS THE FOLLOWING ARGUMENTS ARE ON THE
;   STACK BEFORE THE CALL. FOR MONADIC CALLS ARG1 IS OMMITED
;
;     HIGH MEMORY   ARG1
;          |        ARG2               <-- PTOS,U
;     LOW MEMORY    POINTER TO FPCB
;
;   FOR COMPARES OR MOVES THE STACK ALSO CONTAINS THE PARAMETER WORD
;
;     HIGH MEMORY   ARG1
;          |        ARG2
;          |        TPARAM             <-- PTOS,U
;     LOW MEMORY    POINTER TO FPCB
;
;   ON RETURN FROM ALL STACK CALLS, ALL OF THE ABOVE
;   ARGUMENTS ARE REMOVED FROM THE STACK AND ONLY THE
;   RESULT IS ON THE STACK
;
;
;   FOR ALL STACK CALLS THE POINTER TO THE TOS (PTOS,U)
;   POINTS TO THE ADDRESS JUST ABOVE THE POINTER TO THE
;   FPCB DURING THE OPERATIONS. PTOS,U IS INITIALIZED BY ISTACK.
;
;
;  ON ENTRY TO THE FOLLOWING CODE Y POINTS TO THE LOCATION
;  JUST ABOVE THE ^FPCB. THIS IS ^TOS (PTOS).
;  U CONTAINS THE ADDRESS OF 'ISTACK'. THIS WAS DONE TO REDUCE
;  THE SIZE OF THE NUMEROUS CALLS TO ISTACK.
;
;
;
;**********************
;*******************************************************************
;
;
;
;****************** DYADIC CALLS *********************************
;
;
; COMMON ENTRY FOR STACK CALLS TO:
;   ADD,SUB,MUL,DIV AND REM
;
;***
SDYAD:  equ     *
        lbsr    ISTACK
; Y STILL POINTS TO TOS
        leax    ARG2,u           ; GETARG(^TOS,^ARG2)
        lbsr    GETARG
        bcc     SDYXIT           ; EXIT IF TRAPING NAN ABORT
        bsr     RSIZE            ; TEMP:=^TOS+SIZE(ARG2)
        pshs    a                ; PUSH RESULT SIZE
        leay    a,y
        leax    ARG1,u           ; GETARG(TEMP,^ARG1)
        lbsr    GETARG
        bcc     SDYXIT           ; EXIT IF TRAPPING NAN ABORT
        pshs    y                ; SAVE TEMP (PTR TO RESULT)
        lbsr    DISPAT           ; GO DO FUNCTION
        lbsr    TRAP             ; TRAPS?
        puls    x                ; X:=TEMP
; IFCC CS  IF RESULT SHOULD BE RETURNED THEN
        bcc     EI0015
        lbsr    MOVRSL           ; MOVERESULT(TEMP)
EI0015:                          ; ENDIF
SDYXIT: equ     *
        ldb     ,s               ; GET RESULT SIZE
        addb    #2
        lbsr    CLSTAK           ; CLOSE STACK
        lbra    DO_UP            ; MOVE STACK UP RESULT SIZE + 2 AND EXIT
;
;
;*****************************************
;
; RSIZE
;
; LOCAL SUBROUTINE TO CALCULATE THE SIZE OF THE
;  RESULT. ASSUMES RPREC IS ALREADY STORED ON
;  THE STACK FRAME
;  (CALCULATES SIZE OF ARG2 FOR COMPARES AND THE
;   DESTINATION FOR MOVS.)
;
;  ON EXIT A CONTAINS THE SIZE OF RESULT
;
;****************************************
;
RSIZE:  equ     *
        pshs    y
        lda     RPREC,u          ; GET PRECISION OF RESULT
        lsra                     ; DIVIDE INDEX BY 2
        leay    >SIZTAB,pcr      ; PTR TO CONVERSION TABLE
        lda     a,y              ; GET SIZE
        puls    y,pc             ; RESTORE AND RETURN
;
;*************** MONADIC CALLS ***************************
;
;  STACK CALL
;
;  SQUARE ROOT , INTEGER PART, ABSOLUTE VALUE, NEGATE
;
;
;  COMMON ENTRY FOR STACK CALLS TO MONADIC OPERATIONS:
;     SQRT, INT
;
SMON:   equ     *
        lbsr    ISTACK
; Y STILL CONTAINS ^TOS
        leax    ARG2,u           ; GETARG(^TOS,^ARG2)
        lbsr    GETARG
        bcc     SMONX            ; EXIT IF TRAPPING NAN ABORT
        lbsr    DISPAT           ; GO DO FUNCTION
        lbsr    TRAP             ; TRAPS?
; IFCC CS  IF WE SHOULD RETURN RESULT THEN
        bcc     EI0016
        ldx     PTOS,u           ; MOVERESULT(^TOS)
        lbsr    MOVRSL
EI0016:                          ; ENDIF
SMONX:  equ     *
        lbsr    CLSTAK           ; CLOSE STACK
; UP 2  MOVE REGS UP BY 2 AND EXIT
        ldb     #2               ; B CONTAINS N
        lbra    DO_UP
;
;
;*************** STACK COMPARES *******************************
;
;  SFPCMP
;
;
;  ON ENTRY:
;     S POINTS TO PARAMETER WORD
;   2,S POINTS TO POINTER TO FPCB
;   4,S POINTS TO ARG2 ON USERS STACK
;
;*****************
;
;  SOME LOCAL EQUATES FOR ALL COMPARES:
;    SINCE STACK COMPARES BUILD SOME TEMPORARY AREA
;    BETWEEN THE CALLER'S DATA ON THE STACK AND THE
;    STACK FRAME, THERE ARE SOME ADDITIONAL OFFSETS
;    FROM THE STACK FRAME POINTER
CFLAG:  equ     CALLPC+2         ; 1 = PREDICATE CALL
CSP:    equ     CFLAG+1          ; STACK POINTER JUST BEFORE FINAL RTS
CPARG1: equ     CSP+2            ; POINTER TO ARG1 IN USER STACK
CPARAM: equ     CPARG1+2         ; USER PARAMETER
CFPCB:  equ     CPARAM+2         ; POINTER TO USER'S FPCB
CARG2:  equ     CFPCB+2          ; OFFSET TO ARG2 IN USER STACK
TSIZE:  equ     CPARG1-CALLPC    ; SIZE OF TEMPORARY AREA
;
;
;   MUTUAL PROCESSING FOR ALL STACK COMPARES
;
;  AFTER THE PC IS MOVED DOWN (SEE CODE BELOW) THE
;  STACK FRAME LOOKS LIKE:
;
;        ITEM      SIZE      OFFSET FROM U
;        ARG1       ?
;        ARG2       ?        CARG2
;        TPARAM     2        CPARAM
;        ^FPCB      2        CFPCB
;        ^ARG1      2        CPARG1
;        ^LAST SP   2        CSP
;        PRED. FLAG 1        CFLAG
;        CALLERS PC 2        CALLPC
;        REGS       X
;        STACK FRAME
;                        <------- U
;
SFPCMP: equ     *
; DOWN TSIZE  MOVE REGS DOWN TSIZE BYTES
        ldb     #TSIZE
        lbsr    DWNSUB
        ldx     SIZREG,s         ; GET RETURN PC (PTS ONE PAST OPCODE)
        lda     -1,x             ; GET OPCODE
        ldx     SIZREG+TSIZE+4,s ; GET PARAMETER WORD
        lbsr    ISTACK           ; INIT STACK
        clr     CFLAG,u          ; 0= NON PRED. CALL
        cmpa    #FCPCMP          ; IF A,EQ,#FCPCMP  IF PREDICATE CALL THEN
        bne     EI0017
        inc     CFLAG,u          ; 1 = PRED. CALL
        bra     EI0018           ; ELSE
EI0017:
        cmpa    #FCTPCM          ; IF A,EQ,#FCTPCM  IF PRED. CALL THEN
        bne     EI0019
        inc     CFLAG,u          ; 1 = PRED. CALL
EI0019:                          ; ENDIF
EI0018:                          ; ENDIF
; STACK NOW LOOKS LIKE ABOVE
        bsr     RSIZE            ; TEMP := SIZE(ARG2)
        adda    #CARG2           ; CALCULATE POINTER TO ARG1 ON USER'S STACK
        leax    a,u
        stx     CPARG1,u         ; SAVE IT
        clrb                     ; SIZE(ARG1)
        lbsr    SIZE
        subb    #3               ; CALCULATE POINTER TO LAST SP
        leax    b,x              ; NOTE THAT LAST SP+3 IS ADDRESS OF RESULT IF ANY
;                            LAST SP+1 WILL HOLD FINAL CCREG
        tst     CFLAG,u          ; IFTST (CFLAG,U),NE,#0  NEED SPACE FOR RESULT?
        beq     EI0020
        leax    -1,x             ; IF SO THEN MOVE LAST SP DOWN 1
EI0020:                          ; ENDIF
        stx     CSP,u            ; SAVE LAST SP
;
; TEMPORARY AREA OF STACK IS NOW SETUP
;
        leay    CARG2,u          ; GETARG(ARG2,^ARG2)
        leax    ARG2,u
        ldb     #1
        lbsr    GETARG
        bcc     SCXIT            ; TRAPPING NAN ABORT
        ldy     CPARG1,u         ; GETARG(PARG1,^ARG1)
        leax    ARG1,u
        clrb
        lbsr    GETARG
        bcc     SCXIT            ; TRAPPING NAN ABORT
        lbsr    DISPAT           ; GO DO COMPARE
        lbsr    TRAP             ; TRAPS?
; IFCC CS  IF RESULT SHOULD BE RETURNED
        bcc     EI0021
        ldx     CSP,u            ; GET ADDRESS OF WHERE RESULT,ETC GO
;
; AT THIS POINT X POINTS TO:
;   3,X  RESULT IF ANY
;   1,X  PLACE FOR RETURN PC
;   0,X  PLACE FOR RETURN CCREG
;
        tst     CFLAG,u          ; IFTST (CFLAG,U),NE,#0  IF THERE IS A RESULT (PREDICATE COMPARE)
        beq     EI0022
; MOVA (FRACTR,U),(3,X)  STORE PREDICATE RESULT
        lda     FRACTR,u
        sta     3,x
EI0022:                          ; ENDIF
EI0021:                          ; ENDIF
;
SCXIT:  equ     *
; MOVA (CCREG,U),(,X)  MOVE RETURN CCREG
        lda     CCREG,u
        sta     ,x
; MOVD (CALLPC,U),(1,X)  MOVE PC UP STACK
        ldd     CALLPC,u
        std     1,x
        lbsr    CLSTAK           ; CLOSESTACK
        puls    u,y,x,d,cc       ; RESTORE CALLER'S REGS
        lds     CSP-CALLPC,s     ; GET LAST SP
        puls    cc,pc            ; LOAD CC'S AND RETURN
;
;
;*************** FLOAT TO 16 BIT INTEGER *********************
;
; SFPFXS
;
; STACK CALL
;
SFPFXS: equ     *
        lbsr    ISTACK           ; GO INIT STACK FRAME
        bsr     SFIX_FRNBAK      ; DO COMMON STACK 'FIX' CODE
; IFCC CS  IF RESULT SHOULD BE RETURNED THEN
        bcc     EI0023
; MOVY (FRACTR,U),(-2,X)
        ldy     FRACTR,u
        sty     -2,x
EI0023:                          ; ENDIF
        bra     FIXMUT
;
;
;*************** FLOAT TO 32 BIT INTEGER *********************
;
; SFPFXD
;
; STACK CALL
;
SFPFXD: equ     *
        lbsr    ISTACK           ; GO INIT STACK FRAME
        bsr     SFIX_FRNBAK      ; DO COMMON STACK 'FIX' CODE
; IFCC CS  IF RESULT SHOULD BE RETURNED THEN
        bcc     EI0024
; MOVY (FRACTR,U),(-4,X)
        ldy     FRACTR,u
        sty     -4,x
; MOVY (FRACTR+2,U),(-2,X)
        ldy     FRACTR+2,u
        sty     -2,x
EI0024:                          ; ENDIF
        suba    #2               ; SIZE - 2
FIXMUT: equ     *
        tfr     a,b
        lbsr    CLSTAK           ; CLOSESTACK
        lbra    DO_UP
;
;***********
;
; SFIX
;   LOCAL SUBROUTINE FOR STACK 'FIXES'
;
; ENTER:
;  A = FUNCTION CODE
;  U = POINTER TO STACK FRAME
;  Y = ^TOS
; EXIT:
;  X = POINTER TO ADDRESS ABOVE CALLER'S ARGUMENT
;  A = ARGUMENT SIZE
;  C = 1 IFF RESULT SHOULD BE RETURNED
;
SFIX_FRNBAK: equ *
        leax    ARG2,u           ; GETARG(^TOS,^ARG2)
        lbsr    GETARG
        bcc     OUTFIX_FRNBAK
        lbsr    DISPAT           ; GO DO FIX
        lbsr    RSIZE            ; GET SIZE OF FLOATING ARG
        ldx     PTOS,u           ; X := ^TOS + SIZE(RESULT)
        leax    a,x
        lbsr    TRAP             ; GO DO TRAP IF ANY
OUTFIX_FRNBAK: equ *
        rts
;
;******** 32 BIT INTEGER TO FLOAT **********************************
;
; SFPFLD
;
; STACK CALL
;
SFPFLD: equ     *
        bsr     EPREC            ; GET PRECISION OF RESULT
        cmpa    #PRSIN           ; IF A,NE,#PRSIN  IF NOT SINGLE THEN
        beq     EI0025
        cmpa    #PRDBL           ; IF A,EQ,#PRDBL  IF DOUBLE
        bne     EI0026
; DOWN 2  MOVE REGS DOWN 2
        ldb     #2
        lbsr    DWNSUB
        bra     EI0027           ; ELSE
EI0026:
; DOWN 4  EXTENDED, MOVE REGS DOWN 4
        ldb     #4
        lbsr    DWNSUB
EI0027:                          ; ENDIF
EI0025:                          ; ENDIF
        lda     #FCFLTD          ; SET FUNCTION CODE
        lbsr    ISTACK           ; GO INIT STACK FRAME
; Y STILL POINTS TO TOS
        ldb     #4               ; SET 32 BIT FLAG
; MOVX (,Y),(FRACT2,U)  MOVE 32 BIT INTEGER TO ARG2
        ldx     ,y
        stx     FRACT2,u
; MOVX (2,Y),(FRACT2+2,U)
        ldx     2,y
        stx     FRACT2+2,u
; IFCC EQ  IF LEAST SIGNIFICANT BYTES = ZERO THEN
        bne     EI0028
        ldx     ,y               ; SET CC BITS FROM MS BYTES
EI0028:                          ; ENDIF
        bra     FLSMUT
;
;*************
;
; EPREC - LOCAL SUBROUTINE TO DETERMINE THE PRECISION OF THE
;         RESULT BEFORE THE STACK FRAME IS BUILT.
;
; ON ENTRY THE PTR TO THE FPCB SHOULD BE ON THE STACK
; JUST ABOVE THE RETURN PC (THE ORIGINAL ONE; NOT THE PC
; GENERATED BY THIS CALL).
;
; ON EXIT A CONTAINS THE INDEX LEFT JUSTIFIED
;
;************
;
EPREC:  equ     *
        lda     [SIZREG+4,s]     ; GET FPCB CONTROL BYTE
        anda    #$E0             ; MASK OFF INDEX
        rts
;
;
;*********** 16 BIT INTEGER TO FLOAT ************************
;
; SFPFLS
;
; STACK CALL
;
SFPFLS: equ     *
        bsr     EPREC            ; GET EARLY PRECISION OF RESULT
        cmpa    #PRSIN           ; IF A,NE,#PRSIN  IF NOT SINGLE THEN
        beq     EI0029
        cmpa    #PRDBL           ; IF A,EQ,#PRDBL  IF DOUBLE
        bne     EI0030
; DOWN 4  MOVE REGS DOWN 4
        ldb     #4
        lbsr    DWNSUB
        bra     EI0031           ; ELSE
EI0030:
; DOWN 6  EXTENDED, MOVE REGS DOWN 6
        ldb     #6
        lbsr    DWNSUB
EI0031:                          ; ENDIF
EI0029:                          ; ENDIF
        lda     #FCFLTS          ; SET FUNCTION CODE
        lbsr    ISTACK           ; GO INIT STACK FRAME FOR STACK CALL
; Y STILL POINTS TO TOS
        ldb     #2               ; 16 BIT INTEGER FLAG
; MOVX (,Y),(FRACT2,U)  MOVE 16 BIT INTEGER TO ARG2
        ldx     ,y
        stx     FRACT2,u
;
; MUTUAL PROCESSING FOR STACK 'FLOAT' ROUTINES
;   ON ENTRY:
;    Z = 1 IFF INTEGER EQUALS ZERO
;    B = 2 = 16 BIT INTEGER
;    B = 4 = 32 BIT INTEGER
;
FLSMUT: equ     *
        pshs    b                ; SAVE FLAGS
; IFCC NE  IF NOT ZERO
        beq     EI0032
        clr     TYPE2,u          ; TYPE := NORMALIZED
        bra     EI0033           ; ELSE
EI0032:
; MOVA #TYZERO,(TYPE2,U)  TYPE := ZERO
        lda     #TYZERO
        sta     TYPE2,u
EI0033:                          ; ENDIF
        lbsr    DISPAT           ; GO DO FLOAT
        lbsr    TRAP             ; GO CHECK FOR TRAPS
; IFCC CS  IF RESULT REQUESTED THEN
        bcc     EI0034
        ldx     PTOS,u           ; GET ^TOS
        ldb     ,s               ; GET FLAG (FLAG=NBR OF BYTES IN INTEGER)
        leax    b,x              ; X := TOS + INTEGER SIZE - SIZE(RESULT)
        lbsr    RSIZE
        nega
        leax    a,x
        lbsr    MOVRSL           ; MOVERESULT(X)
EI0034:                          ; ENDIF
        puls    b                ; RESTORE FLAG
        lda     RPREC,u          ; GET PRECISION
        lbsr    CLSTAK           ; CLOSESTACK
        cmpd    #4               ; IF D,EQ,#4  IF 32 BIT INTEGER AND SINGLE PRECISION RESULT THEN
        bne     EI0035
; UP 2
        ldb     #2               ; B CONTAINS N
        lbra    DO_UP
EI0035:                          ; ENDIF
        puls    u,y,x,d,cc,pc
;
;********** MOVE (CONVERT) TOP OF STACK ******************
;
; SFPMOV
;
; STACK CALL
;
; ON ENTRY STACK CONTAINS:
;      ARG2
;      PARAMETER WORD    <-- PTOS,U
;      POINTER TO FPCB
;
SFPMOV: equ     *
        ldd     ,y               ; GET SIZE PARAMETER
        bsr     SIZEQ            ; COMPARE PREC(ARG2) TO PREC(RESULT)
; IFCC EQ  IF PREC(ARG2) = PREC(RESULT)
        bne     EI0036
;   THIS IS BASICALLY A NOP
; UP 4  MOVE REGS UP BY 4 AND EXIT
        ldb     #4               ; B CONTAINS N
        lbra    DO_UP
EI0036:                          ; ENDIF  MOVE IS AN IMPLIED OPERATION (CONVERT)
;   Y STILL POINTS TO TOS
        ldd     ,y               ; GET SIZE PARAMETER AGAIN
        lda     #16              ; SHIFT LEFT 4 BITS
        mul                      ; A=PREC(ARG2); B=PREC(RESULT)*16
        tsta                     ; IFTST A,EQ,#0  IF ARG2 IS SINGLE THEN
        bne     EI0037
        cmpb    #$20             ; IF B,GE,#$20  IF SINGLE TO EXTENDED THEN
        blt     EI0038
; DOWN 2
        ldb     #2
        lbsr    DWNSUB
EI0038:                          ; ENDIF
EI0037:                          ; ENDIF
        lda     #FCMOV           ; SET FUNCTION CODE
        ldx     ,y               ; X = PARAMETER WORD
        lbsr    ISTACK           ; ISTACK(^TOS,FCMOV)
        leay    2,y              ; GETARG(^TOS+2,^ARG2)
        leax    ARG2,u
        clrb                     ; FLAG TO INDICATE SOURCE ARG (ARG2)
        lbsr    GETARG
        bcc     SMOVXT           ; EXIT IF TRAPPING NAN
        lbsr    DISPAT           ; GO DO CONVERT
;    CALCULATE RESULT ADDR EVEN IF WE DON'T HAVE TO RETURN RESULT
        ldx     PTOS,u           ; X := ^TOS+2 + SIZE(ARG2) - SIZE(RESULT)
        leax    2,x
        clrb                     ; SIZE(ARG2)
        lbsr    SIZE
        leax    b,x
        lbsr    RSIZE            ; SIZE(RESULT)
        nega                     ; -SIZE(RESULT)
        leax    a,x
        tfr     x,d              ; PUT RESULT ADDRESS IN D TOO
        lbsr    TRAP             ; CHECK FOR TRAPS
; IFCC CS  IF WE SHOULD RETURN A RESULT THEN
        bcc     EI0039
        lbsr    MOVRSL           ; MOVERESULT(X)
EI0039:                          ; ENDIF
;
;  CALCULATE THE DISTANCE BETWEEN THE ADDRESS JUST ABOVE
;  THE RETURN PC AND THE BOTTOM OF THE ARGUMENT. THIS
;  IS THE DISTANCE THE STACK SHOULD BE MOVED UP.
;
;  (CALLPC + 2,U) IS THE ADDRESS JUST ABOVE THE PC
;  D CONTAINS THE ADDR OF THE RESULT
;
SMOVXT: equ     *
        lbsr    CLSTAK           ; CLOSESTACK
        leay    CALLPC+2,u       ; GET ADDR JUST ABOVE RETURN PC.
        pshs    y
        subd    ,s++             ; CALCULATE DISTANCE TO MOVE REGS UP
        lbne    DO_UP            ; IF NEEDED, GO MOVE UP AND EXIT
        puls    u,y,x,d,cc,pc    ; NO MOVE UP NEEDED, EXIT
;
;
;************
;
; SIZEQ
;
; COMPARE PRECISIONS OF ARGUMENTS FOR MOV
; LOCAL SUBROUTINE FOR STACK AND REGISTER MOVES
;
; ON ENTRY: D CONTAINS THE PARAMETER WORD
; ON EXIT: Z = 1 IFF ARGUMENTS ARE SAME PRECISION
;          A CONTAINS PRECISION OF SOURCE (ARG2)
;          B IS DESTROYED
;
;************
;
SIZEQ:  equ     *
        tfr     b,a              ; COPY PRECISION BYTE INTO A TOO
        anda    #$F              ; GET PRECISION OF RESULT
        pshs    a                ; PUSH IT
        lda     #16              ; MOVE PRECISION OF ARG2 TO A-REG
        mul
        cmpa    ,s+              ; COMPARE PREC(ARG2) TO PREC(RESULT)
        rts
;
;
;******* CONVERT DECIMAL BCD STRING TO FLOATING (INS)  **********
;
; SFPDB
;
; STACK CALL
;
; ON ENTRY STACK LOOKS LIKE
;       ENTRY                   SIZE     POINTER
;       BCD STRING              26
;       ^FPCB                    2
;
SFPDB:  equ     *
        lbsr    ISTACK           ; INIT STACK FRAME
; MOVA (POFF,Y),(P,U)  STORE P IN STACK FRAME
        lda     POFF,y
        sta     P,u
        sty     FRACT2,u         ; DECBIN ONLY GETS PTR TO BCD STRING
        lbsr    DISPAT           ; GO DO DECBIN
        lbsr    RSIZE            ; CALCULATE ADDR OF RESULT
        tfr     a,b
        negb                     ; TEMP := ^TOS +27 -SIZE(RESULT)
        sex
        addd    PTOS,u
        addd    #26
        tfr     d,x              ; TEMP IS NOW IN X
        lbsr    TRAP             ; GO CHECK TRAPS
; IFCC CS  IF RESULT SHOULD BE RETURNED THEN
        bcc     EI0040
        lbsr    MOVRSL           ; MOVERESULT(TEMP)
EI0040:                          ; ENDIF
; D CONTAINS PTR TO RESULT
        bra     SMOVXT           ; GO MOVE REGS UP, ETC. AND EXIT
;
;************* FLOATING TO BCD STRING (OUTS) *******************
;
; SFPBD
;
; STACK CALL
;
; STACK BEFORE CALL
;      ARG2    (4,8 OR 10 BYTES)
;      K       1 BYTE
;      ^FPCB   2 BYTES
;
SFPBD:  equ     *
        lbsr    EPREC            ; GET PRECISION OF ARG2
; MAKE ROOM FOR RESULT
        cmpa    #PRSIN           ; IF A,EQ,#PRSIN  IF SINGLE THEN
        bne     EI0041
; DOWN 19  {26-7}
        ldb     #19
        lbsr    DWNSUB
        bra     EI0042           ; ELSE
EI0041:
        cmpa    #PRDBL           ; IF A,EQ,#PRDBL  IF DOUBLE THEN
        bne     EI0043
; DOWN 15  {26-11}
        ldb     #15
        lbsr    DWNSUB
        bra     EI0044           ; ELSE {EXTENDED}
EI0043:
; DOWN 13  {26-13}
        ldb     #13
        lbsr    DWNSUB
EI0044:                          ; ENDIF
EI0042:                          ; ENDIF
        lda     #FCBNDC          ; SET FUNCTION OPCODE
        lbsr    ISTACK           ; INIT STACK FRAME
; MOVA (,Y+),(K,U)  MOVE K ONTO THE STACK FRAME.AND BUMP Y
        lda     ,y+
        sta     K,u
        leax    CALLPC+2,u       ; GET ADDR OF RESULT
        stx     FRACTR,u         ; STORE ^ TO RESULT IN RESULT FRACTION
; Y PTS TO ARG2
        leax    ARG2,u           ; GETARG(^TOS+1,^ARG2)
        lbsr    GETARG
        bcc     SBDXIT           ; TRAPPING NAN ABORT
        lbsr    DISPAT           ; GO TO BINDEC
        lbsr    TRAP             ; PROCESS TRAPS (RESULT ALREADY RETURNED)
SBDXIT: equ     *
        lbsr    CLSTAK           ; CLOSESTACK
        puls    u,y,x,d,cc,pc    ; ADIOS
;
;QQQQQQQ
;


;;; GETPUT.SA
;
;   G E T P U T
;
;       THIS SOURCE INCLUDES 2 CALLABLE SUBROUTINES
;       THAT AID THE FRONT AND BACKEND PROCESSORS
;       TO GET AND PUT ARGUMENTS FROM USER MEMORY TO
;       THE INTERNAL STACK FRAME
;         1. GETARG
;         2. MOVRSL
;
;   MAJOR REVISIONS:
;     REVISER    DATE     REASON
;   JOEL BONEY  021480   ORIGINAL
;   JOEL BONEY  070280   SIZE REDUCTION
;   JOEL BONEY  071080   MORE SIZE REDUCTION
;   JOEL BONEY  072080   FIXED MOVRSL TO RETURN DENRM. NBRS.
;   JOEL BONEY  072580   MOD IREG/ISTACK TO SAVE PARAMETER WD.
;   JOEL BONEY  081480   REMOVE BIAS FROM EXTENDED DENORMALIZED.
;   JOEL BONEY  081980   IMPROVE PERFORMANCE
;   JOEL BONEY  082680   MOVE CODE THAT COPIES TSTAT TO FPCB
;                        FROM 'CLSTAK' TO 'TRAP'.
;   JOEL BONEY  082680   DONAN CALLS IOPSET INSTEAD OF IOP
;   JOEL BONEY  082980   UPDATE TO DRAFT 6.0. RM AND RP NO LONGER
;                        FORCE NORMALIZE MODE.
;   GREG S      103080   ASSURE THAT THE MSBIT OF EXTENDED INF'S
;                        IS A DON'T CARE.
;   GREG S      121680   INSERT TEST SO EXT. NORMALIZED VALUES
;                        AT MIN. EXP. DON'T GET TYPED AS NOT NORM.
;
;   COPYRIGHT (C) 1980 BY MOTOROLA
;
;
;********************************************************************
;
;*******************************************************************
;
;  LINKING LOADER DEFINITIONS
;
;*******************************************************************
;
;
;   G E T A R G
;
;     GET AN ARGUMENT FROM USER MEMORY AND PUT IT IN THE
;     STACK FRAME. DO THE NECESSARY EXPANSION TO INTERNAL
;     FORMAT. IF A NAN OCCURS, CHECK FOR A TRAPPING NAN.
;     IF THE ARGUMENT IS DENORMALIZED, CHECK TO SEE IF
;     IT SHOULD BE NORMALIZED DURING THE EXPANSION.
;
; ON ENTRY:
;     X = POINTER TO LOCATION OF ARGUMENT ON STACK FRAME
;     Y = POINTER TO ARGUMENT IN USER MEMORY
;     U = POINTER TO STACK FRAME
;     FOR CMP B=0 FOR ARG1; B.NE.0 FOR ARG2
;     FOR MOV B=0 FOR ARG2; B.NE.0 FOR RESULT
;     FOR OTHER FUNCTION B= DON'T CARE
;
; ON EXIT:
;     ALL REGISTERS RESTORED EXCEPT CC BITS
;     C = 1 NO TRAPPING NAN OCCURED OR TRAP HANDLER WANTS
;           US TO PROCEED.
;     C = 0 TRAPPING NAN OCCURED AND THE TRAP HANDLER
;           WANTS TO ABORT
;
; NOTE:
;     SINCE GETARG IS CALLED BY NEARLY EVERY FUNCTION, AND
;     SINCE CONSIDERABLE TIME COULD BE SPENT EXPANDING THE
;     ARGUMENTS, GETARG IS WRITTEN TO BE AS FAST AS IS
;     REASONABLY POSSIBLE. CONSIDERABLE BYTE SAVINGS CAN
;     BE OBTAINED IF THE MODIFIER WISHES TO SACRIFICE SPEED.
;
;******************************************************************
;
; THE MAIN PART OF GETARG DETERMINES THE PRECISION OF THE ARGUMENT
; AND THEN CALLS THE APPROPRIATE SUBROUTINE TO HANDLE
; THAT PRECISION OF ARGUMENT
;
GETARG: pshs    d                ; SAVE IT
;  SINCE ALL PRECISIONS HANDLE THE SIGN THE SAME WAY,
;  DO IT ONCE HERE.
        lda     ,y               ; GET SIGN
        anda    #$80
        sta     SIGN,x           ; STORE IN STACK FRAME
        lbsr    PREC             ; GET PRECISION OF ARGUMENT
; IFCC EQ  IF SINGLE
        bne     EI0045
        bsr     GETSGL
        bra     EI0046           ; ELSE
EI0045:
        cmpb    #2               ; IF B,EQ,#2
        bne     EI0047
        lbsr    GETDBL
        bra     EI0048           ; ELSE
EI0047:
        lbsr    GETEXT
EI0048:                          ; ENDIF
EI0046:                          ; ENDIF
        orcc    #$01             ; NO TRAPPING NAN
        puls    d,pc
;
;*************************
;
;  GETSGL - SUBPROCEDURE TO GETARG
;     GET A SINGLE PRECISION ARGUMENT FROM THE USER MEMORY AND
;     PUT IT ON THE STACK FRAME. DO THE EXPANSION TO INTERNAL
;     FORMAT. IF A NAN OCCURS CHECK FOR TRAPPING NAN. IF ARG
;     IS DENORMALIZED, CHECK TO SEE IF IT SHOULD BE NORMALIZED.
;
;  ON ENTRY: SAME AS GETARG EXCEPT B IS UNDEFINED
;  ON EXIT:  SAME AS GETARG EXCEPT D IS DESTROYED
;
;*************************
;
GETSGL: ldd     2,y              ; GET 16 LSB'S OF FRACTION FROM USER MEMORY
        std     FRACT+1,x        ; STORE THEM ON STACK FRAME
        ldb     ,y               ; GET SIGN + 7 BITS OF EXPONENT
        lda     1,y              ; GET 1 BIT OF EXPONENT + 7 BITS OF FRACTION
        rola                     ; SHIFT OUT EXPONENT
        rolb                     ; SHIFT IN EXPONENT BIT
        lsra                     ; SHIFT BACK FRACTION
        ora     #BIT7            ; ADD EXPLICIT 1.0 BIT
        sta     FRACT,x          ; STORE UPPER 8 BITS OF FRACTION
        clra
        subd    #SBIAS           ; MAKE EXPONENT 2'S COMPLEMENT
        std     EXP,x            ; SAVE EXPONENT
        cmpd    #-127            ; IF D,NE,#-127  IF TYPE NOT ZERO OR DENORMALIZED
        beq     EI0049
;   {MUST BE INFINITY,NAN OR NORMALIZED}
        cmpd    #128             ; IF D,NE,#128  IF NORMALIZED
        beq     EI0050
        rts                      ; EXIT HERE FOR SPEED (Z=1)
        bra     EI0051           ; ELSE .  INFINITY OR NAN
EI0050:
        bsr     CLREXP           ; RESET EXPLICIT 1.0 BIT IN FRACTION
; MOVD #$7FFF,(EXP,X)  SET CORRECT EXPONENT
        ldd     #$7FFF
        std     EXP,x
        lbsr    TFRACT           ; SEE IF FRACTION = 0
; IFCC NE  MUST BE A NAN
        beq     EI0052
        bsr     DONAN            ; GO DO NAN PROCESSING
        bra     EI0053           ; ELSE .  {INFINITY}
EI0052:
; MOVA #TYINF,(TYPE,X)  TYPE := INFINITY
        lda     #TYINF
        sta     TYPE,x
EI0053:                          ; ENDIF
EI0051:                          ; ENDIF
;
        bra     EI0054           ; ELSE .  { ZERO OR DENORMALIZED}
EI0049:
        bsr     CLREXP           ; RESET EXPLICIT 1.0
        lbsr    TFRACT           ; SEE IF FRACTION = 0
; IFCC NE  IF DENORMALIZED THEN
        beq     EI0055
        inc     EXP+1,x          ; EXPONENT = -126
; MOVA #TYNNRM,(TYPE,X)  TYPE := NOT NORMALIZED
        lda     #TYNNRM
        sta     TYPE,x
        bsr     TSTNRM           ; GO NORMALIZE IF REQUIRED
        bra     EI0056           ; ELSE .  {ZERO}
EI0055:
; MOVD #$8000,(EXP,X)  SET CORRECT EXPONENT
        ldd     #$8000
        std     EXP,x
; MOVA #TYZERO,(TYPE,X)  TYPE := ZERO
        lda     #TYZERO
        sta     TYPE,x
EI0056:                          ; ENDIF
EI0054:                          ; ENDIF
SGLOUT: rts
;
;  D O N A N
;
;  SUBROUTINE (OF SORTS) TO DO PROCESSING FOR A NAN
;
;  IF THE NAN IS NON-TRAPPING, THEN TAKE A NORMAL EXIT WITH
;     THE TYPE SET TO NAN.
;
;  IF THE NAN IS A TRAPPING NAN THEN DO THE TRAP AND
;     EXIT TO THE CALLER OF GETARG WITH THE C BIT
;     RETURNED BY THE TRAP HANDLER. I KNOW THIS IS
;     TERRIBLY UNSTRUCTURED BUT IT SAVES MANY BYTES
;     OF CODE AND IMPROVES AVERAGE PERFORMANCE A LOT.
;
;
DONAN:  equ     *
; MOVA #TYNAN,(TYPE,X)  TYPE := NAN
        lda     #TYNAN
        sta     TYPE,x
        lda     FRACT,x          ; IF NAN IS TRAPPING NAN THEN
        rola                     ; TEST BIT 6 (TRAPPING NAN BIT)
        bmi     DON1             ; IF NOT TRAPPING NAN
        rts                      ; THEN EXIT TO CALLER
DON1:   equ     *                ; ELSE
        lda     #5               ; INVALID OPERATION = 5
        lbsr    IOPSET
        lbsr    TRAP             ; GO TRAP IF ENABLED
        leas    4,s              ; RETURN TO CALLER OF GETARG (WITH C)
        puls    d,pc
;
;****************************
;
; CLREXP - CLEAR EXPLICIT 1.0 IN FRACTION
;
CLREXP: equ     *
        lsl     FRACT,x          ; MOVE MSB INT CARRY
        lsr     FRACT,x          ; MOVE A ZERO BACK
        rts
;
;**********************
;
; TSTNRM
;   TEST A DENORMALIZED NUMBER TO SEE IF IT SHOULD BE
;   NORMALIZED (NRM SET IN FPCB).
;   IF SO DO THE NORMALIZATION AND SET TYPE
;   TO NORMALIZED.
;
;   DESTROYS A REG
;
TSTNRM: equ     *
        lda     [PFPCB,u]        ; CHECK FOR NORMALIZE MODE
        bita    #CTLNRM
; IFCC NE  IF NORMALIZE MODE
        beq     EI0057
        lbsr    SNORM
EI0057:                          ; ENDIF
        rts
;
;***************************
;
; GETDBL - SUBPROCEDURE TO GETARG
;
;    GET A DOUBLE PRECISION ARGUMENT FROM THE USER MEMORY
;    AND PUT IT ON THE STACK FRAME. DO THE EXPANSION TO
;    THE INTERNAL FORM. IF A NAN OCCURS, CHECK FOR A
;    TRAPPING NAN. IF ARGUMENT IS DENORMALIZED, CHECK TO
;    SEE IF IT SHOULD BE NORMALIZED.
;
; ENTRY: SAME AS GETARG EXCEPT B IS UNDEFINED
; EXIT:  SAME AS GETARG EXCEPT D IS DESTROYED
;
;*****************************
;
;
GETDBL: equ     *
;  MOVE FRACTION FROM USER MEMORY TO STACK FRAME A BYTE
;  AT A TIME. DO THE NECESSARY SHIFTING ALONG THE WAY
        lda     #6               ; PUT LOOP CTR ON STACK
        pshs    a,y,u            ; ALONG WITH SOME OTHER REGS
        leay    1,y              ; Y NOW POINTS TO USER FRACTION
        leau    FRACT,x          ; X NOW POINTS TO STACK FRAME FRACT.
DBLOOP: equ     *
        ldd     ,y+              ; GET 'LAST' BYTE - UPPER 3 BITS ARE
;                              DON'T CARES
        lslb                     ; SHIFT 3 BITS FROM NEXT
        rola                     ; INTO LAST
        lslb
        rola
        lslb
        rola
        sta     ,u+              ; STORE PARTIAL ANSWER IN STACK FRAME
        dec     ,s               ; DEC LOOP CTR
        bne     DBLOOP
        stb     ,u               ; STORE LAST 5 BITS
        puls    a,y,u
; BSETA BIT7,(FRACT,X)  SET EXPLICIT 1.0 IN FRACTION
        lda     FRACT,x
        ora     #(BIT7)
        sta     FRACT,x
        ldd     ,y               ; GET SIGN PLUS EXPONENT
; SRD 4
; N IS OKAY; DO THE SHIFTS
        lsra
        rorb
        lsra
        rorb
        lsra
        rorb
        lsra
        rorb
        anda    #$07
        subd    #DBIAS           ; REMOVE BIAS - MAKE 2'S COMPLEMENT
        std     EXP,x
        cmpd    #-1023           ; IF D,NE,#-1023  IF NOT ZERO OR DENORMALIZED THEN
        beq     EI0058
        cmpd    #1024            ; IF D,NE,#1024  IF NORMALIZED THEN
        beq     EI0059
        rts                      ; EXIT HERE FOR SPEED (Z=1)
        bra     EI0060           ; ELSE .  {INFINITY OR NAN}
EI0059:
        bsr     CLREXP           ; RESET 1.0 BIT IN FRACTION
; MOVD #$7FFF,(EXP,X)  GET CORRECT EXPONENT
        ldd     #$7FFF
        std     EXP,x
        lbsr    TFRACT           ; IF FRATION NE 0 THEN
; IFCC NE  {NAN}
        beq     EI0061
        bsr     DONAN            ; DO NAN PROCESSING
        bra     EI0062           ; ELSE {INFINITY}
EI0061:
; MOVA #TYINF,(TYPE,X)  TYPE := INFINITY
        lda     #TYINF
        sta     TYPE,x
EI0062:                          ; ENDIF
EI0060:                          ; ENDIF
        bra     EI0063           ; ELSE .  {ZERO OR DENORMALIZED}
EI0058:
        bsr     CLREXP           ; RESET 1.0 BIT IN FRACTION
        lbsr    TFRACT           ; IF FRACT NE 0 THEN [DENORMALIZED]
; IFCC NE
        beq     EI0064
        inc     EXP+1,x          ; EXPONENT = -1022
; MOVA #TYNNRM,(TYPE,X)  TYPE := NOT NORMALIZED
        lda     #TYNNRM
        sta     TYPE,x
        bsr     TSTNRM           ; GO NORMALIZED IF REQUIRED
        bra     EI0065           ; ELSE .  {ZERO}
EI0064:
; MOVD #$8000,(EXP,X)  GET CORRECT EXPONENT
        ldd     #$8000
        std     EXP,x
; MOVA #TYZERO,(TYPE,X)  TYPE := ZERO
        lda     #TYZERO
        sta     TYPE,x
EI0065:                          ; ENDIF
EI0063:                          ; ENDIF
DBLOUT: equ     *
        rts                      ; RETURN
;
;
;*************************************************************
;
;    GETEXT - SUBPROCEDURE TO GETARG
;
;      GET AN EXTENDED PRECISION ARGUMENT FROM USER MEMORY AND
;      PUT IT ON THE STACK FRAME. DO EXPANSION TO INTERNAL
;      FORMAT. IF A NAN OCCURS CHECK FOR A TRAPPING NAN.
;
;    ENTRY: SAME AS GETARG EXCEPT B IS UNDEFINED
;    EXIT:  SAME AS GETARG EXCEPT D IS DESTROYED
;
;*************************************************************
;
GETEXT: equ     *
; MOVD (2,Y),(FRACT,X)  MOVE FRACTION ONTO STACK FRAME
        ldd     2,y
        std     FRACT,x
; MOVD (4,Y),(FRACT+2,X)
        ldd     4,y
        std     FRACT+2,x
; MOVD (6,Y),(FRACT+4,X)
        ldd     6,y
        std     FRACT+4,x
; MOVD (8,Y),(FRACT+6,X)
        ldd     8,y
        std     FRACT+6,x
        ldd     ,y               ; GET SIGN AND EXPONENT
        anda    #$7F             ; REMOVE SIGN BIT
        cmpd    #$4000           ; IF D,EQ,#$4000  IF ZERO OR DENORMALIZED THEN
        bne     EI0066
        lbsr    TFRACT           ; TEST FRACTION FOR ZERO
; IFCC EQ  IF ZERO THEN
        bne     EI0067
; MOVD #$8000,(EXP,X)  EXPONENT = $8000
        ldd     #$8000
        std     EXP,x
; MOVA #TYZERO,(TYPE,X)  TYPE <- ZERO
        lda     #TYZERO
        sta     TYPE,x
        bra     EI0068           ; ELSE .  {DENORMALIZED}
EI0067:
; MOVD #$C000,(EXP,X)  EXPONENT = -16384
        ldd     #$C000
        std     EXP,x
        tst     FRACT,x          ; SEE IF FRACT IS NORMALIZED
        bmi     EXTOUT           ; IF SO, EXIT WITH TYPE <- NORMALIZED
; MOVA #TYNNRM,(TYPE,X)  ELSE, TYPE <- NOT NORMALIZED
        lda     #TYNNRM
        sta     TYPE,x
        lbsr    TSTNRM           ; GO NORMALIZE IF REQUIRED
EI0068:                          ; ENDIF
        bra     EI0069           ; ELSE
EI0066:
        cmpd    #$3FFF           ; IF D,EQ,#$3FFF  IF INFINITY OR NAN THEN
        bne     EI0070
        lsl     FRACT,x          ; ASSURE THAT MSB OF FRACT IS 0
        lsr     FRACT,x
; MOVD #$7FFF,(EXP,X)  EXPONENT = $7FFF
        ldd     #$7FFF
        std     EXP,x
        lbsr    TFRACT           ; TEST FRACTION FOR ZERO
; IFCC EQ  IF INFINITY THEN
        bne     EI0071
; MOVA #TYINF,(TYPE,X)  TYPE = INFINITY
        lda     #TYINF
        sta     TYPE,x
        bra     EI0072           ; ELSE
EI0071:
        lbsr    DONAN            ; GO DO NAN PROCESSING
EI0072:                          ; ENDIF
        bra     EI0073           ; ELSE .  {PLAIN OLD NUMBER}
EI0070:
        lsla                     ; CONVERT 15 TO 16 BIT SIGNED EXPONENT
        asra
        std     EXP,x            ; SAVE EXPONENT
        tst     FRACT,x          ; IFTST (FRACT,X),LT,0  IF NORMALIZED THEN
        bge     EI0074
        rts
        bra     EI0075           ; ELSE
EI0074:
; MOVA #TYNNRM,(TYPE,X)  TYPE := NOT NORMALIZED
        lda     #TYNNRM
        sta     TYPE,x
EI0075:                          ; ENDIF
EI0073:                          ; ENDIF
EI0069:                          ; ENDIF
EXTOUT: equ     *
        rts
;
;**************************************************************
;
;
;  M O V E  R E S U L T
;
;  MOVE RESULT ON STACK FRAME TO USER MEMORY. DO THE
;  NECESSARY COMPACTION TO MEMORY FORMAT.
;
;  ON ENTRY:
;    X = POINTER TO RESULT IN USER MEMORY
;    U = POINTER TO STACK FRAME
;
;  ON EXIT:
;    ALL REGISTERS RESTORED
;
;
;
;******************************************************************
;
; THE MAIN PART OF MOVERESULT DETERMINES THE PRECISION OF THE ARGUMENT
; AND THEN CALLS THE APPROPRIATE SUBROUTINE TO HANDLE THAT
; PRECISION ARGUMENT.
;
MOVRSL: equ     *
        pshs    d,y,cc
        leay    RESULT,u         ; GET PTR TO RESULT ON STACK
        ldb     RPREC,u          ; GET PRECISION OF RESULT
; IFCC EQ
        bne     EI0076
        bsr     PUTSGL           ; SINGLE
        bra     EI0077           ; ELSE
EI0076:
        cmpb    #2               ; IF B,EQ,#2
        bne     EI0078
        bsr     PUTDBL           ; DOUBLE
        bra     EI0079           ; ELSE
EI0078:
        lbsr    PUTEXT           ; EXTENDED
EI0079:                          ; ENDIF
EI0077:                          ; ENDIF
        puls    d,y,cc,pc        ; RETURN
;
;
;********************************************************
;
;  PUTSGL - STORE SINGLE RESULT IN EXTERNAL MEMORY
;
;    MOVE RESULT FROM INTERNAL STACK FRAME TO EXTERNAL
;    RESULT. DO THE NECESSARY COMPACTION
;
;  ON ENTRY:
;    Y = POINTER TO RESULT ON STACK FRAME
;    X = POINTER TO RESULT IN USER MEMORY
;
;  ON EXIT:
;    D AND CC ARE MODIFIED
;
;********************************************************
;
PUTSGL: equ     *
; MOVE FRACTION OVER
        ldd     FRACT,y          ; GET 16 MSB OF FRACTION
        lsla                     ; SHIFT OUT 1.0 BIT. WILL BE SHIFTED RIGHT LATER
        std     1,x
; MOVA (FRACT+2,Y),(3,X)  MOVE LSB OF FRACTION
        lda     FRACT+2,y
        sta     3,x
        ldd     EXP,y            ; GET EXPONENT
;  LOOK FOR SPECIAL CASES
        cmpd    #$8000           ; IF D,EQ,#$8000  IF ZERO
        bne     EI0080
        clra                     ; SET EXPONENT = 0
        bra     EI0081           ; ELSE
EI0080:
        cmpd    #$7FFF           ; IF D,EQ,#$7FFF  IF INFINITY OR NAN
        bne     EI0082
        clra                     ; SET EXP = MAX($00FF)
        bra     EI0083           ; ELSE {NORMALIZED  OR DENORMALIZED}
EI0082:
        addd    #SBIAS           ; ADD BIAS
        cmpd    #1               ; IF D,EQ,#1  IF EXP=1 THEN IT MIGHT BE DENORMALIZED
        bne     EI0084
        tst     FRACT,y          ; IFTST (FRACT,Y),GE,#0  IF MS FRACTION BIT NOT SET THEN
        blt     EI0085
        clrb                     ; D=0
EI0085:                          ; ENDIF
EI0084:                          ; ENDIF
EI0083:                          ; ENDIF
EI0081:                          ; ENDIF
        lsrb                     ; SHIFT LSB OF EXP INTO C
        ror     1,x              ; AND INTO FRACTION
        orb     SIGN,y           ; SET SIGN
        stb     ,x               ; STORE EXPONENT AND SIGN
        rts
;
;********************************************************
;
;  PUTDBL - STORE DOUBLE RESULT IN EXTERNAL MEMORY
;
;    MOVE RESULT FROM INTERNAL STACK FRAME TO EXTERNAL
;    RESULT. DO THE NECESSARY COMPACTION
;
;  ON ENTRY:
;    Y = POINTER TO RESULT ON STACK FRAME
;    X = POINTER TO RESULT IN USER MEMORY
;
;  ON EXIT:
;    D AND CC ARE MODIFIED
;
;********************************************************
;
;
; MACRO USED TO SHIFT DOUBLE RESULT FRACTION
; 1 BIT RIGHT.
;
;
; ENTER HERE
;
PUTDBL: equ     *
        bsr     MOVIT            ; MOVE FRACTION TO USER MEMORY
; POSITION FRACTION IN WORD
        ldd     1,x              ; GET FIRST 2 BYTES OF FRACTION
        anda    #$7F             ; CLEAR OUT 1.0 BIT
; RIGHT1 SHIFT  WHOLE THING RIGHT 3 BITS
        lsra
        rorb
        ror     3,x
        ror     4,x
        ror     5,x
        ror     6,x
        ror     7,x
; RIGHT1
        lsra
        rorb
        ror     3,x
        ror     4,x
        ror     5,x
        ror     6,x
        ror     7,x
; RIGHT1
        lsra
        rorb
        ror     3,x
        ror     4,x
        ror     5,x
        ror     6,x
        ror     7,x
        std     1,x              ; RESTORE FIRST 2 BYTES OF FRACTION
        ldd     EXP,y            ; GET EXPONENT
; LOOK FOR SPECIAL CASES
        cmpd    #$8000           ; IF D,EQ,#$8000  IF ZERO
        bne     EI0086
        clra                     ; SET EXPONENT = 0
        bra     EI0087           ; ELSE
EI0086:
        cmpd    #$7FFF           ; IF D,EQ,#$7FFF  IF INFINITY OR NAN
        bne     EI0088
        lda     #$7              ; SET EXPONENT = MAX ($7FF)
        bra     EI0089           ; ELSE
EI0088:
        addd    #DBIAS           ; ADD BIAS
        cmpd    #1               ; IF D,EQ,#1  IF EXP=1 THEN IT MIGHT BE DENORMALIZED
        bne     EI0090
        tst     FRACT,y          ; IFTST (FRACT,Y),GE,#0  IF MS FRACTION BIT NOT SET THEN
        blt     EI0091
        clrb                     ; D=0
EI0091:                          ; ENDIF
EI0090:                          ; ENDIF
EI0089:                          ; ENDIF
EI0087:                          ; ENDIF
; SLD 4  SHIFT EXPONENT LEFT 4
; CATCH THE ILLEGAL CASES
        lslb
        rola
        lslb
        rola
        lslb
        rola
        lslb
        rola
        orb     1,x              ; OR ON 4 MSB'S OF FRACTION
        ora     SIGN,y
        std     ,x
        rts
;
;*****************************************************
;
; MOVIT - LOCAL SUBROUTINE TO MOVE 7 BYTE FRACTION
;         FROM 'FRACT,Y' TO '1,X'.
; DESTROYS D
;
MOVIT:  equ     *
; MOVD (FRACT,Y),(1,X)
        ldd     FRACT,y
        std     1,x
; MOVD (FRACT+2,Y),(3,X)
        ldd     FRACT+2,y
        std     3,x
; MOVD (FRACT+4,Y),(5,X)
        ldd     FRACT+4,y
        std     5,x
; MOVA (FRACT+6,Y),(7,X)
        lda     FRACT+6,y
        sta     7,x
        rts
;
;********************************************************
;
;  PUTEXT - STORE EXTENDED RESULT IN EXTERNAL MEMORY
;
;    MOVE RESULT FROM INTERNAL STACK FRAME TO EXTERNAL
;    RESULT. DO THE NECESSARY COMPACTION
;
;  ON ENTRY:
;    Y = POINTER TO RESULT ON STACK FRAME
;    X = POINTER TO RESULT IN USER MEMORY
;
;  ON EXIT:
;    D AND CC ARE MODIFIED
;
;********************************************************
;
PUTEXT: equ     *
        leax    1,x              ; MOVE FRACTION TO EXTERNAL MEMORY
        bsr     MOVIT
; MOVA (FRACT+7,Y),(8,X)  MOVE 8TH BYTE
        lda     FRACT+7,y
        sta     8,x
        leax    -1,x             ; RESTORE X
        ldd     EXP,y            ; GET EXPONENT
        cmpd    #$8000           ; IF D,EQ,#$8000  IF ZERO
        bne     EI0092
        lsra                     ; SET EXPONENT = 4000
        bra     EI0093           ; ELSE
EI0092:
        cmpd    #$7FFF           ; IF D,EQ,#$7FFF  IF INFINITY OR NAN
        bne     EI0094
        lsra                     ; SET EXPONENT = #$3FFF
        bra     EI0095           ; ELSE [  NORMALIZED OR NOT NORMALIZED ]
EI0094:
        anda    #$7F             ; CLEAR SIGN BIT
EI0095:                          ; ENDIF
EI0093:                          ; ENDIF
        ora     SIGN,y           ; SET SIGN
        std     ,x               ; SAVE EXPONENT
        rts
;
;
;******************************************************************
;
;  T R A P
;
;    CHECK FOR ENABLED TRAPS. GO TO TRAP HANDLER IF TRAP FOUND.
;    IF TRAP OCCURS, THE TRAP HANDLER WILL RECEIVE AN INDEX
;    IN THE A-REGISTER OF:
;       0  INVALID OPERATION
;       1  OVERFLOW
;       2  UNDERFLOW
;       3  DIVIDE BY ZERO
;       4  UNORDERED
;       5  INTEGER OVERFLOW
;       6  INEXACT
;
;    IF MORE THAN ONE ENABLED TRAP OCCURED, THE ONE WITH THE
;    HIGHEST PRIORITY IS TAKEN. 0 HAS HIGHEST PRIORITY AND
;    6 THE LOWEST.
;
;    FOR COMPARES THAT TRAP ON UNORDERED, UNORDERED WILL
;    WILL BE ENABLED FOR THE DURATION OF THIS
;    ROUTINE (NOT PERMANENTLY).
;
;
;  ON ENTRY:
;    U POINTS TO STACK FRAME
;
;  ON EXIT:
;    C = 1 IF NO TRAP OCCURED OR USER TRAP HANDLER WANTS
;          US TO CONTINUE WITH THE ARGUMENT.
;    C = 0 IF TRAP OCCURED AND USER DOES NOT WANT US TO
;          RETURN A RESULT OR TO CONTINUE.
;    CC IS DESTROYED ON EXIT
;
;******************************************************************
;
TRAP:   equ     *
        tst     TSTAT,u          ; IFTST (TSTAT,U),EQ,#0  DO A QUICK EXIT IF NO BITS ARE SET
        bne     EI0096
        orcc    #$01
        rts
EI0096:                          ; ENDIF
        pshs    d,x
        ldx     PFPCB,u          ; GET POINTER TO FPCB
        ldd     TSTAT,u          ; GET BOTH STATUS BYTES
        bita    #ERRIOP          ; IOP ERROR?
; IFCC NE
        beq     EI0097
        stb     SS,x             ; STORE SECONDARY STATUS
EI0097:                          ; ENDIF
        ora     ERR,x            ; OR IN CURRENT STATUS BITS
        sta     ERR,x            ; STORE IN USER'S FPCB
        ldb     ENB,x            ; GET ENABLE BITS
        lda     FUNCT,u          ; GET FUNCTION CODE
        bita    #TONUN
; IFCC NE  IF TRAP ON UNORDERED COMPARE THEN
        beq     EI0098
        orb     #ENBUN           ; ENABLE UNORDERED TRAP
EI0098:                          ; ENDIF
        andb    TSTAT,u          ; AND WITH ERROR STATUS FROM THIS OPERATION
; IFCC NE  IF ENABLED ERROR THEN
        beq     EI0099
        lda     #-1              ; INIT FOR LOOP INDEX
TRLOOP: equ     *
        inca                     ; INCR INDEX
        lsrb                     ; FOUND HIGHEST ENABLED TRAP?
        bcc     TRLOOP           ; LOOP IF NOT
        pshs    x,y,u,d          ; PROTECT REGS FROM USER
        jsr     [TRAPV,x]        ; GO TO USER TRAP HANDLER
        puls    x,y,u,d          ; RESTORE REGS
        bra     EI0100           ; ELSE
EI0099:
        orcc    #$01             ; CARRY = 1 = NO TRAP OCCURED
EI0100:                          ; ENDIF
        ldd     #0               ; CLEAR OUT TEMP STATUS
        std     TSTAT,u
        puls    x,d,pc
;
;
;********************************************************************
;
; I R E G
;
;   INITIALIZE THE STACK FRAME ON A REGISTER CALL. CREATE THE
;   STACK FRAME AND INITIALIZE MANY OF THE LOCATIONS IN THE
;   STACK FRAME.
;
;   ON ENTRY:
;      A CONTAINS THE FUNCTION NUMBER
;      X CONTAINS TPARAM IF MOVE OR COMPARE
;
;   ON EXIT:
;      ALL REGISTERS RESTORED
;      U-REG POINTS TO NEWLY CREATED STACK FRAME
;
;*********************************************************************
;
IREG:   equ     *
        leas    -FRMSIZ,s        ; CARVE OFF SPACE FOR STACK FRAME
        ldu     DREG,s           ; LOAD PTR TO FPCB
;
;
;   MUTUAL CODE ALSO SHARED BY ISTACK.
;   ASSUMES D IS ON THE STACK WHEN ENTERING HERE
;
IXIT:   equ     *
        stu     PFPCB,s          ; STORE PTR TO FPCB
        sta     FUNCT,s          ; SAVE FUNCTION NBR.
        stx     TPARAM,s         ; SAVE PARAMETER WD (IF ANY)
; CLEAR ALL STACK FRAME ENTRIES FROM 'TYPE1'
; DOWN TO AND INCLUDING STIKY
        leau    TYPE1+1,s        ; GET PTR TO TOP OF AREA TO CLEAR
        pshs    d,x,y            ; SAVE REGS
        ldd     #0               ; D=0
        ldx     #0               ; D,X, AND Y ARE CLEARED (6 BYTES)
        leay    ,x               ; Y=0 TOO
; FAST CLEAR TAKES 75 CYLES
        pshu    d,x,y
        pshu    d,x,y            ; 6 * 6 = 36 BYTES
        pshu    d,x,y
        pshu    d,x,y
        pshu    d,x,y
        pshu    d,x,y
        pshu    d,x              ; + 4 MORE MAKES 40
        leau    6,s              ; U NOW POINTS TO STACK FRAME
        stx     TSTAT,u          ; CLEAR TSTAT
        incb                     ; B=1 (RESULT PRECISION)
        lbsr    PREC             ; GET PRECISION OF RESULT
        stb     RPREC,u
        puls    d,x,y            ; RESTORE REGS
        jmp     [ISTKPC,u]       ; RETURN THRU PC ON STACK
;
;
;*****************************************************************
;
; I S T A C K
;
;   INIT STACK FRAME FOR STACK CALL. RESERVES SPACE ON THE
;   STACK AND INITIALIZES SOME VARIABLES.
;
;   ON ENTRY;
;     A CONTAINS THE FUNCTION NBR.
;     Y CONTAINS A POINTER TO THE TOP OF STACK (TOS). ASSUMES
;       THE POINTER TO THE FPCB IS AT TOS-2
;
;   ON EXIT:
;     U-REG POINTS TO STACK FRAMES
;     ALL OTHER REGISTERS RESTORED EXCEPT CC
;
;*****************************************************************
;
ISTACK: equ     *
        leas    -FRMSIZ,s        ; CARVE OFF SPACE FOR STACK FRAME
        sty     PTOS,s           ; SAVE TOS PTR
        ldu     -2,y             ; LOAD PTR TO FPCB
        bra     IXIT             ; GO TAKE MUTUAL EXIT WITH IREG
;
;
;*****************************************************************
;
; C L S T A K
;
;  CLOSE STACK FRAME. POP THE WHOLE STACK FRAME OFF OF THE STACK
;  BACK TO THE USER'S CCREG
;
;  CAUTION: ANYTHING ON THE STACK BELOW THE STACK
;           FRAME WILL BE LOST
;
;  X IS DESTROYED
;
;******************************************************************
;
CLSTAK: equ     *
        ldx     ,s               ; GET RETURN ADDRESS
        leas    ,u               ; CARVE UP TO U
        leas    FRMSIZ+2,s       ; POP STACK FRAME PLUS IREGPC OR ISTKPC
        jmp     ,x               ; EXIT
;


;;; PROCS.SA
;
;
; LINKING LOADER DEFINITIONS
;
;
; REVISION HISTORY:
;
;   DATE        PROGRAMMER     REASON
;
;  28.MAY.80    G. STEVENS     ORIGINAL
;  06.JUN.80    G. STEVENS     FIX TFRACT
;  10.JUL.80    J. BONEY       CHANGE TFRACT,SNORM
;  15.JUL.80    J. BONEY       MAKE ENORM,SNORM & LNORM
;                              USE MUTUAL CODE.
;  19.AUG.80    G. STEVENS     LNORM SETS TYPE PROPERLY
;  20.AUG.80    J. BONEY       SPEED UP TFRACT
;  08.0CT.80    G. STEVENS     CORRECT STACK OFFSET IN ENORM
;  09.OCT.80    G. STEVENS     CORRECT ADDR. MODE IN TFRACT
;
;
;*****************************************************
;
;    G L O B A L  P R O C E D U R E S
;
;*******************************************************
;
;
;   THESE PROCEDURES ARE USED BY ALL MODULES AND
;   HENCE ARE GLOBAL.
;
;   IF THESE PROCEDURES NEED SUB-PROCEDURES, THEY ARE
;   INCLUDED HERE. IF THE SUB-PROCEDURES ARE
;   GENERAL PURPOSE, THEY ARE CONSIDERED PROCEDURES
;   IN THEIR OWN RIGHT
;
;   IF PROCEDURES ARE ONLY USED LOCALLY BY A MODULE
;   THEY ARE NOT INCLUDED HERE.  THEY ARE
;   IN THE MODULE THAT USES THEM
;
;
;
;*****************************************************
;
;
;************
;
; TFRACT - TEST FRACTION FOR ZERO
;    AND SETS THE Z BIT IF THE RESULT IS ZERO
;
; ENTRY:
;    X = POINTER TO ARGUMENT ON STACK FRAME
;
; EXIT:
;    D = DESTROYED
;    Z = 1 IF ALL FRACTION BITS ARE ZERO
;
;**************
;
TFRACT: equ     *
        ldd     FRACT,x          ; TEST FOR ZERO 2 BYTES AT A TIME
        bne     TFOUT
        ldd     FRACT+2,x
        bne     TFOUT            ; EXIT AS SOON AS A NON ZERO WORD OCCURS
        ldd     FRACT+4,x
        bne     TFOUT
        ldd     FRACT+6,x
        bne     TFOUT
        lda     FRACT+8,x        ; CHECK LAST BYTE
TFOUT:  equ     *
        rts                      ; EXIT WITH Z
;
;
;*****************************************************
;
;   LNORM,SNORM - NORMALIZE A NUMBER
;           THAT IS IN INTERNAL FORM
;
;   ON ENTRY: X POINTS TO THE ARGUMENT ON THE STACK FRAME
;
;   ON EXIT:  THE NUMBER POINTED TO BY X IS NORMALIZED
;             Z IS SET IF FRACTION WAS ZERO. ALSO THE
;               NUMBER IS SET TO TRUE ZERO
;             V IS SET IF NUMBER BECAME DENORMALIZED
;               DURING NORMALIZATION.
;             Z AND V ARE CLEARED OTHERWISE
;
;   NOTE: MUCH OF THE CODE IS SHARED WITH THE 'ENORM'
;   PROCEDURE. IT IS IDENTICAL TO SNORM/LNORM EXCEPT
;   FOR ITS LOOP TERMINATION CONDITIONS. THEREFORE
;   SNORM/LNORM PUSH A FLAG ON THE STACK THAT IS USED
;   BY THE MUTUAL CODE TO DETERMINE WHICH LOOP TERMINATOR
;   TO USE.
;*******************************************************
;
SNORM:  equ     *                ; DOUBLE ENTRY FOR THIS ROUTINE
LNORM:  equ     *
        pshs    d,y              ; SAVE CALLER'S REGS
        clr     TYPE,x           ; SET TYPE TO NORMALIZED
        clr     ,-S              ; FLAG = 0 = SNORM,LNORM CALL
;
MUTNRM: equ     *                ; ENORM ENTRY PT.
;
        bsr     TFRACT           ; IF FRACTION = 0 THEN
; IFCC EQ
        bne     EI0101
; MOVD #$8000,(EXP,X)  SET TO ZERO
        ldd     #$8000
        std     EXP,x
; MOVA #TYZERO,(TYPE,X)  CHANGE TYPE TO ZERO
        lda     #TYZERO
        sta     TYPE,x
        orcc    #Z               ; SET Z BIT (V=0)
        bra     SNOUT            ; EXIT
EI0101:                          ; ENDIF
        ldy     EXP,x            ; PUT EXPONENT IN REG FOR SPEED
        lda     FRACT,x          ; PUT MSB OF FRACTION IN REG FOR SPEED
        tst     ,s               ; IFTST (,S),EQ,#0  SNORM/LNORM CALL
        bne     EI0102
        tsta                     ; EXIT IF ALREADY
        bmi     SNOUT            ; NORMALIZED.
;
        bra     EI0103           ; ELSE ENORM  CALL
EI0102:
        cmpy    3,s              ; IF Y,LE,(3,S)  EXIT IF ALREADY
        bgt     EI0104
        bra     SNOUT            ; AT ORIGINAL EXPONENT
;
EI0104:                          ; ENDIF
;
EI0103:                          ; ENDIF
;
SNLOOP: equ     *
; DECY .  DEC EXPONENT
        leay    -1,y
        cmpy    #$8000           ; IF Y,EQ,#$8000  IF DOWN TO MIN EXPONENT THEN
        bne     EI0105
        sta     FRACT,x          ; RESTORE FRACCTION AND EXPONENT
        sty     EXP,x
; MOVA #TYNNRM,(TYPE,X)  CHANGE TYPE TO NOT NORMALIZED
        lda     #TYNNRM
        sta     TYPE,x
        orcc    #V               ; SET V BIT (Z=0)
        bra     SNOUT            ; EXIT
EI0105:                          ; ENDIF
        lsl     FRACT+8,x        ; SHIFT FRACTION 1 BIT LEFT
        rol     FRACT+7,x
        rol     FRACT+6,x
        rol     FRACT+5,x
        rol     FRACT+4,x
        rol     FRACT+3,x
        rol     FRACT+2,x
        rol     FRACT+1,x
        rola
        tst     ,s               ; IFTST (,S),EQ,#0  IF SNORM/LNORM CALL
        bne     EI0106
        tsta                     ; BRANCH IF NOT
        bpl     SNLOOP           ; YET NORMALIZED
;
        bra     EI0107           ; ELSE ENORM  CALL
EI0106:
        cmpy    3,s              ; IF Y,GT,(3,S)  BRANCH IF NOT YET
        ble     EI0108
        bra     SNLOOP           ; ORIGINAL EXPONENT
;
EI0108:                          ; ENDIF
;
EI0107:                          ; ENDIF
        sta     FRACT,x          ; RESTORE FRCT AND EXPONENT
        sty     EXP,x
        andcc   #$F9             ; CLEAR Z AND V BIT
SNOUT:  equ     *
        leas    1,s              ; CLEAN UP STACK
        puls    d,y,pc           ; RESTORE AND RETURN
;*******************************************************
;
;    ENORM - NORMALIZE AN EXTENDED PRECISION NUMBER
;    THAT IS IN INTERNAL FORM TO ITS ORIGINAL
;    PRECISION
;
;    ON ENTRY: X POINTS TO ARGUMENT ON THE STACK FRAME
;              Y CONTAINS ORIGINAL EXPONENT OF THE ARG.
;
;    ON EXIT:  THE NUMBER POINTED TO BY X IS NORMALIZED
;    TO IT'S ORIGINAL PRECISION.
;              Z IS SET IF THE FRACTION WAS ZERO. ADDITIONALLY
;    THE NUMBER IS SET TO A TRUE ZERO
;              V IS SET IF THE NUMBER BECAME DENORMALIZED
;    DURING NORMALIZATION.
;
;    NOTE: MOST NUMBERS LEAVE THIS ROUTINE UNNORMALIZED.
;    SINCE THE INNER PORTION OF THE LOOP OF THIS ALGORITHM
;    WAS ALMOST IDENTICAL TO SNORM/LNORM THEY WERE COMBINED.
;    A FLAG IS PUSHED ONTO THE STACK BEFORE THE CALL TO
;    THE MUTUAL CODE TO DIFFERENTIATE THE UNSIMILAR CODE.
;
;**********************************************************
;
ENORM:  pshs    d,y              ; SAVE CALLERS'S REGS
        ldb     #1               ; SET FLAG FOR
        stb     ,-S              ; ENORM CALL
        bra     MUTNRM           ; GO JOIN MUTUAL NORM. CODE
;
;
;***********************************************************
;
; P R E C
;
;    THIS ROUTINE DETERMINES THE PRECISION OF AN ARGUMENT IN
;    USER MEMORY.  THE VALUE RETURNED IS AN INDEX
;    DEFINED AS:
;      SINGLE    = 0
;      DOUBLE    = 2
;      EXTENDED  = 4
;      EXTENDED ROUNDED TO SINGLE = 6
;      EXTENDED ROUNDED TO DOUBLE = 8
;
;    PREC KNOWS ABOUT MOV AND CMP AND WILL RETURN THE
;    PROPER PRECISION INDEX.
;
;    ENTRY:
;      U = POINTER TO STACK FRAME
;      FOR CMP B = 0 FOR ARG1; B.NE.0 FOR ARG2
;      FOR MOV B = 0 FOR ARG2; B.NE.0 FOR RESULT
;      FOR ALL OTHERS B IS A DON'T CARE
;
;    EXIT;
;      B = PRECISION INDEX
;      Z = 1 IFF B = 0
;      ALL REGISTERS RESTORED EXCEPT CC BITS
;
;   **** MAJOR REVISIONS *****
;    REVISOR      DATE      REASON
;    JOEL BONEY  022980    ORIGINAL
;    JOEL BONEY  031980    FASTER
;
;
;**********************************************************
;
PREC:   equ     *
        tst     FUNCT,u          ; IFTST (FUNCT,U),GE,#0  IF NOT MIXED ARGUMENTS
        blt     EI0109
        ldb     [PFPCB,u]        ; GET FPCB CONTROL WORD. BITS 5-7 ARE PRECISION
        lsrb                     ; POSITION PRECISION IN 4LSB
        lsrb
        lsrb
        lsrb
        andb    #$0E             ; PRECISION NOW 0,2,4,6 OR 8
        rts                      ; ADIOS
        bra     EI0110           ; ELSE COMPARE  OR MOVE
EI0109:
        pshs    a
        lda     TPARAM+1,u       ; GET PRECISION BYTE FROM STACK
        tstb                     ; IFTST B,EQ,#0  IF UPPER NYBBLE THEN
        bne     EI0111
        anda    #$70             ; POSITION IT
        lsra
        lsra
        lsra
        bra     EI0112           ; ELSE LOWER  NYBBLE
EI0111:
        anda    #$7              ; POSITION IT
        lsla
EI0112:                          ; ENDIF
        tfr     a,b              ; PUT RESULT IN B
        puls    a,pc             ; EXIT
EI0110:                          ; ENDIF
;
;
;***********************************************************
;
; S I Z E
;
;    THIS ROUTINE DETERMINES THE SIZE OF AN ARGUMENT IN
;    USER MEMORY.  THE VALUE RETURNED IS:
;      SINGLE    = 4
;      DOUBLE    = 8
;      EXTENDED  = 10
;
;    SIZE KNOWS ABOUT MOV AND CMP AND WILL RETURN THE
;    PROPER SIZE.
;
;    ENTRY:
;      U = POINTER TO STACK FRAME
;      FOR CMP B = 0 FOR ARG1; B.NE.0 FOR ARG2
;      FOR MOV B = 0 FOR ARG2; B.NE.0 FOR RESULT
;      FOR ALL OTHERS B IS A DON'T CARE
;
;    EXIT;
;      B = SIZE
;      ALL REGISTERS RESTORED EXCEPT CC BITS
;
;
;  ***** MAJOR REVISIONS *****
;   REVISOR     DATE      REASON
;   JOEL BONEY  022980    ORIGINAL
;
;**********************************************************
;
SIZE:   equ     *
        pshs    x
        leax    >SIZTAB,pcr      ; POINT TO SIZE TABLE
        bsr     PREC             ; GO GET PRECISION
        lsrb                     ; DIVIDE INDEX BY 2
        ldb     b,x              ; CONVERT TO SIZE
        puls    x,pc
;
; TABLE TO CONVERT PRECISION INDEX TO SIZE
;
SIZTAB: equ     *
        fcb     4,8,10,10,10
;
;


;;; CHECK.SA
;
;
; LINKING LOADER DEFINTIONS
;
;
;
; REVISION HISTORY:
;   DATE        PROGRAMMER     REASON
;
;  23.MAY.80    G. STEVENS     ORIGINAL
;  28.MAY.80    G. STEVENS     REWRITE CKINVD
;  03.JUNE.80   G. STEVENS     MAKE CKINVD HANDLE NAN,ZEROS
;                              AND INFINITIES CORRECTLY
;  21.AUG.80    G. STEVENS     REMOVE IOP 17 FROM DIVZER
;
;
;  HERE ARE SOME OF THE COMPONENT ROUTINES
; FOR THE FP09. THEY INCLUDE CHKZER, CHECK
; ZERO AGAINST THE ROUNDING MODES; CHECK
; CHECK INFINITY AGAINST A/P MODES OF
; CLOSURE; DIVZER, HANDLES DIVISION BY ZERO;
; RTNAN, BUILD UP A "NAN" WITH PROPER
; NAN ADDRES INSERTED.
;
;**************************************************************
;
;  PROCEDURE CHKZER
;
;  THIS ROUTINE CHECKS ZERO AGAINST ROUNDING
; MODES IN A FLP ADDITION WHEN BOTH OPERANDS
; ARE ZERO IN ORDER TO RETURN A ZERO RESULT
; OF THE CORRECT SIGN. IF SIGNS ARE THE SAME
; A ZERO OF THAT SIGN IS RETURNED. IF THE
; SIGN ARE OPPOSITE THEN +0 IS RETURNED
; IN ROUDING MODES RN,RZ,RP AND -O IS
; RETURNED IN ROUNDING MODE RM.
;
; RETURN A ZERO TO RESULT
;
CHKZER: lbsr    RTAR1
;
; NOW CHECK TO SEE IF THE SIGN NEEDS
; MODIFYING.
;
        lda     ARG1,u
        eora    ARG2,u
;
; IF THE SIGNS ARE NOT EQUAL, CHECK THE ROUNDING
; MODE TO DETERMINE THE PROPER SIGN.
;
; IFCC LT
        bge     EI0113
        lda     [PFPCB,u]
        anda    #CTLRND          ; GET ROUNDING MODE INFO.
        cmpa    #BIT1+BIT2       ; IF A,GE,#BIT1+BIT2  RM MODE
        blt     EI0114
        lda     #BIT7
        sta     RESULT,u         ; RETURN -0
;
        bra     EI0115           ; ELSE
EI0114:
        clr     RESULT,u         ; RETURN +0
EI0115:                          ; ENDIF
EI0113:                          ; ENDIF
;
        rts                      ; RETURN
;
;******************************************************************
;
;  PROCEDURE  CHKINF
;
;   THIS ROUTINE CHECKS INFINITY AGAINST
; CLOSURE MODES IN A FLP ADDITION WHEN
; BOTH OPERANDS ARE INFINITY TO DETERMINE
; WHETHER TO RETURN INFINITY OR A NAN
; WITH PROPER INVALID OPERATION CODE
;
;
; CHECK FOR A/P MODES
;
CHKINF: lda     [PFPCB,u]
        anda    #BIT0
; IFCC GT  AFFINE MODE
        ble     EI0116
        lda     ARG1,u
        eora    ARG2,u
;
; IF SIGNS THE SAME RETURN INFINITY
; OF THAT SIGN.
;
; IFCC GE
        blt     EI0117
        lbsr    RTAR1
;
; IF SIGNS DIFFER RETURN "NAN" AND
; SET IOP = 2
;
        bra     EI0118           ; ELSE
EI0117:
; IOP 2  (+INF)+(-INF); AFFINE MODE
; CHECK FOR ILLEGAL CASES
; NOT ILLEGAL
        lda     #(2)
        lbsr    IOPSUB           ; SET IOP CODE,IOP BIT & RETURN A NAN
EI0118:                          ; ENDIF
;
; ELSE IN THE PROTECTIVE MODE RETURN NAN
; AND SET IOP = 8
;
        bra     EI0119           ; ELSE
EI0116:
; IOP 8  +/-  INF; PROTECTIVE MODE
; CHECK FOR ILLEGAL CASES
; NOT ILLEGAL
        lda     #(8)
        lbsr    IOPSUB           ; SET IOP CODE,IOP BIT & RETURN A NAN
EI0119:                          ; ENDIF
;
        rts                      ; RETURN
;
;**************************************************************
;
; PROCEDURE  DIVZER
;
;  THIS ROUTINE HANDLES THE CASE OF DIVISION
; BY ZERO.
;
; ON ENTRY: ARG2 CONTAINS A TRUE ZERO
;           U - STACK FRAME POINTER
;
; ON EXIT: RESULT CONTAINS AN INFINITY W/
;          SIGN OF THE INPUT ARGUMENT.
;          U, S - UNCHANGED
;          X,Y,D,CC - DESTROYED
;
; OPERATION: THE DIVISION BY ZERO FLAG IN TSTAT IS SET
; AND AN INFINITY OF THE SIGN OF THE INPUT ARGUMENT IS
; RETURNED IN THE STACK FRAME RESULT.
;
;
; CHECK DIVISION BY ZERO TRAP ENABLE
;
DIVZER: equ     *
;
; BSETA BIT3,(TSTAT,U)
        lda     TSTAT,u
        ora     #(BIT3)
        sta     TSTAT,u
        lbsr    RTINF
;
        rts                      ; RETURN
;
;*****************************************************************
;
; PROCEDURE  CKINVD
;
;     CKINVD CHECKS FOR AN INVALID RESULT OF AN ARITHMETIC
; OPERATION. IF THE RESULTIS UNORMALIZED AND THE DESTINATION
; IS SINGLE OR DOUBLE THEN SIGNAL IOP. = 16 AND RETURN A
; NON TRAPPING NAN.
;
;
CKINVD: equ     *
;
; CHECK FOR ZERO OR NAN OR INFINITY
;
        ldd     EXPR,u
        cmpd    #INFEX           ; IF D,NE,#INFEX
        beq     EI0120
        cmpd    #ZEROEX          ; IF D,NE,#ZEROEX
        beq     EI0121
;
; CHECK THE PRECISION OF THE RESULT
;
        lda     RPREC,u
        cmpa    #DBL             ; IF A,LE,#DBL  SINGLE OR DOUBLE
        bgt     EI0122
        lbsr    ISDNRM           ; CHECK FOR DENORMALZED
; IFCC EQ  RESULT IS DENORMALIZD
        bne     EI0123
        ldd     EXPR,u           ; SUBTRACT BIAS FROM EXPONENT
        subd    #01
        std     EXPR,u
;
        bra     EI0124           ; ELSE
EI0123:
        lda     FRACTR,u
; IFCC GE  NOT NORMALIZED
        blt     EI0125
; IOP 16  SIGNAL INVALID OPERATION
; CHECK FOR ILLEGAL CASES
; NOT ILLEGAL
        lda     #(16)
        lbsr    IOPSUB           ; SET IOP CODE,IOP BIT & RETURN A NAN
;
EI0125:                          ; ENDIF  NOT NORMALIZED
;
EI0124:                          ; ENDIF  IS DENORMALIZED
;
EI0122:                          ; ENDIF  SINGLE OR DOUBLE
;
EI0121:                          ; ENDIF  NOT A ZERO
;
EI0120:                          ; ENDIF  NOT A NAN OR INFINITY
;
;
        rts                      ; RETURN
;
;


;;; NOTRAP.SA
;
; LINKING LOADER DEFINITIONS
;
;
;
; REVISION HISTORY:
;   DATE        PROGRAMMER     REASON
;
;  28.MAY.80    G. STEVENS     ORIGINAL
;  03.AUG.80    G. STEVENS     FIX MIN & MAX TABLES
;  13.AUG.80    G. STEVENS     REWRITE UNFLNT W/ UTILITIES
;  21.AUG.80    G. STEVENS     REWORK NOTRAP AND FIX TYPO
;  22.AUG.80    G. STEVENS     SET INEXACT FLAG IN OVFLNT
;  25.AUG.80    G. STEVENS     USE NEW TABLE IN UNFLNT
;  27.AUG.80    J. BONEY       FIX TYPOS IN OVFLNT
;  05.SEP.80    G. STEVENS     CLEAR ERROVF IN OVFLNT
;  03.OCT.80    G. STEVENS     FIX BITCNT TBL. REF. IN UNFLNT
;  08.DEC.80    J. BONEY       OVFLNT-CHANGED BRA CLROVF TO BSR CLROVF
;
;
;
; HERE IS A BUNCH OF COMMONLY USED TABLES
;
;
; MAX EXPONENT TABLE
;
MAXTBL: fdb     SMAXEX           ; SINGLE
        fdb     DMAXEX           ; DOUBLE
        fdb     EMAXEX           ; EXTENDED
        fdb     EMAXEX           ; EXT. FORCE TO SINGLE
        fdb     EMAXEX           ; EXT. FORCE TO DOUBLE
;
; MIN EXPONENT TABLE
;
MINTBL: fdb     SMINEX           ; SINGLE
        fdb     DMINEX           ; DOUBLE
        fdb     EMINEX           ; EXTENDED
        fdb     EMINEX           ; EXT. FORCE TO SINGLE
        fdb     EMINEX           ; EXT. FORCE TO DOUBLE
;
;
;
; BIT COUNT TABLE ( TELLS HOW MANY BITS
; OF SIGNIFICANCE THERE GIVEN A CERTAIN
; PRECISION )
;
BITCNT_NOTRAP: fdb 25            ; SINGLE
        fdb     54               ; DOUBLE
        fdb     65               ; EXTENDED
        fdb     25               ; EXT. FORCE TO SINGLE
        fdb     54               ; EXT. FORCE TO DOUBLE
;
;
; HERE ARE THE "NO TRAP" OVERFLOW AND UNDERFLOW
; HANDLERS.
;
;*****************************************************************
;
; SUBROUTINE  UNFLNT
;
;    UNFLNT HANDLES UNDERFLOW WHEN THE UNDERFLOW
; TRAP IS DISABLED.
;
; ON ENTRY: STCK FRAME RESULT CONTAINS INPUT ARGUMENT.
;           U - POINTER TO THE STACK FRAME
;
; ON EXIT: STACK FAME RESULT CONTAINS A DENORMALIZED
;          VALUE OR TRUE ZERO.
;          U,S - UNCHANGED
;          X,Y,D,CC - DESTROYED
;
; OPERATION:
;       THE RESULT IS DENORMALIZED ROUNDED AND SET TO
; A TRUE ZERO IF NECCESSARY. IF THE ROUNDING MODE IS
; NOT EITHER ROUND TO - INFINITY OR + INFINITY, THEN
; THE UNDERFLOW FLAG IS SET.
;
;
UNFLNT: equ     *
;
; GET PROPER MIN. EXPONENT
;
        leay    BITCNT_NOTRAP,pcr
        leax    >DNMTBL,pcr      ; EXPONENT TABLE
        ldb     RPREC,u          ; DETERMONE PRECISION
        abx                      ; PTR INTO EXPONENT TABLE
        leay    b,y              ; PTR INTO BITCNT TABLE
;
; TAKE DIFFERENCE OF MIN. AND ACTUAL
; EXPONENTS
;
        ldd     0,x
        subd    EXPR,u
;
; IF THE EXPONENT DIFFERENCE MEANS THAT THE FRACTION
; AND THE GUARD BIT WILL BECOME ZERO UPON DENORMALIZING
; THEN JUST OR THESE BITS INTO THE STIKY AND ZERO THEM OUT.
;
        leax    RESULT,u
        cmpd    0,y              ; IF D,GT,(0,Y)
        ble     EI0126
        lbsr    FILSKY           ; FILL STIKY
;
; ELSE DENORMALIZE THE FRACTION AS PLANNED
;
        bra     EI0127           ; ELSE
EI0126:
        lbsr    DENORM           ; DENORMALIZE THE FRACTION
;
EI0127:                          ; ENDIF
;
        lbsr    ROUND            ; ROUND RESULT
;
; IF THE FRACTION BECAME ZERO AS A RESULT OF DENORMALIZING
; AND ROUNDING, THEN SET THE RESULT TO A TRUE ZERO.
;
        lbsr    TFRACT
; IFCC EQ  FRACTION IS ZERO
        bne     EI0128
        ldd     #$8000           ; ZERO EXPONENT
        std     EXPR,u
        lda     #TYZERO          ; ZERO TYPE
        sta     TYPER,u
;
; ELSE SET THE PROPER DENORMALIZED EXPONENT
;
        bra     EI0129           ; ELSE
EI0128:
        leax    MINTBL,pcr       ; MINIMUM EXPONENT TABLE
        ldb     RPREC,u          ; PRECISION INDEX
        ldd     b,x              ; DENORMALIZED EXPONENT
        std     EXPR,u
;
EI0129:                          ; ENDIF
;
; CHECK ROUNDING MODE; IF NOT RN OR RP THEN CLEAR
; THE UNDERFLOW FLAG.
;
        lda     [PFPCB,u]        ; CONTROL BYTE IN FPCB
        anda    #CTLRND          ; ROUND BITS
        cmpa    #RN              ; IF A,NE,#RN  NOT RP
        beq     EI0130
        cmpa    #RZ              ; IF A,NE,#RZ  NOT RM
        beq     EI0131
        lda     TSTAT,u
        anda    #$FF-ERRUNF      ; CLEAR UNDERFLOW FLAG
        sta     TSTAT,u
;
EI0131:                          ; ENDIF
EI0130:                          ; ENDIF
;
;
        rts                      ; RETURN
;
;
;
;
;****************************************************************
;
; SUBROUTINE  OVFLNT
;
;   OVFLNT HANDLES THE OVERFLOW WHEN THE OVERFLOW
; TRAP IS DISABLED.
;
; ON ENTRY: STACK FRAME RESULT CONTAINS THE INPUT
;           ARGUMENT
;
; ON EXIT: U,S - UNCHANGED
;          X,Y,D,CC - DESTROYED
;
;
OVFLNT: equ     *
;
        lda     TSTAT,u
        ora     #ERRINX          ; SET INEXACT RESULT BIT
        sta     TSTAT,u
;
; CASE( ROUNDING MODE ) TO DETERMINE ACTION
; TO BE TAKEN.
;
        lda     [PFPCB,u]        ; CONTROL WORD
        anda    #CTLRND          ; ROUNDING BITS
;
; CASE OF ROUND TO MINUS INFINITY
;
        cmpa    #RM              ; IF A,EQ,#RM
        bne     EI0132
        bsr     CLROVF           ; CLEAR OVERFLOW FLAG
;
        lda     RESULT,u
; IFCC GE  RESULT POSITIVE
        blt     EI0133
        lda     FRACTR,u
;
; IF RESULT IS POSITIVE AND NORMALIZED
; THEN DELIVER LARGEST POSSIBLE NUMBER
; TO DESTINATION.
;
; IFCC LT  RESULT NORMALIZED
        bge     EI0134
        leax    >LARGE,pcr       ; LARGE CONSTANT
        bsr     MVRES            ; MOVE TO RESULT
;
EI0134:                          ; ENDIF
;
; ELSE IF RESULT POSITIVE AND NOT NORMALIZED
; THEN DELIVER SIGNIFICAND AND LARGEST
; EXPONENT TO DESTINATION.
;
        bsr     SETEXP           ; SET LARGEST EXPONENT
;
; ELSE IF THE RESULT IS NEGATIVE THEN RETURN
; MINUS INFINITY TO DESTINATION.
;
        bra     EI0135           ; ELSE RESULT  IS NEGATIVE
EI0133:
        leax    >INFIN,pcr       ; INFINITY CONSTANT
        bsr     MVNRES           ; MOVE TO RESULT AND NEGATE
;
EI0135:                          ; ENDIF  RESULT IS POSITIVE
;
; CASE OF ROUND TO PLUS INFINITY
;
        bra     EI0136           ; ELSE
EI0132:
        cmpa    #RP              ; IF A,EQ,#RP
        bne     EI0137
        bsr     CLROVF
;
        lda     RESULT,u
; IFCC LT  RESULT NEGATIVE
        bge     EI0138
        lda     FRACTR,u
;
; IF THE RESULT IS NEGATIVE AND NORMALIZED
; THEN DELIVER LARGEST NEGATIVE NUMBER TO
; DESTINATION.
;
; IFCC LT  RESULT NORMALIZED
        bge     EI0139
        leax    >LARGE,pcr       ; LARGE CONSTANT
        bsr     MVNRES           ; MOVE TO RESULT AND SET NEGATIVE
;
EI0139:                          ; ENDIF
;
; ELSE IF RESULT IS NEGATIVE AND NOT NORMALIZED
; THEN DELIVER SIGNIFICAND AND LARGEST EXPONENT
; TO DESTINATION.
;
        bsr     SETEXP           ; SET EXPONENT GIVEN THE PRECISION
;
; ELSE IF THE RESULT IS POSITIVE THEN
; DELIVER PLUS INFINITY TIO DESTINATION
;
        bra     EI0140           ; ELSE RESULT  IS POSITIVE
EI0138:
        leax    >INFIN,pcr       ; INFINITY CONSTANT
        bsr     MVRES            ; MOVE TO RESULT
;
EI0140:                          ; ENDIF  RESULT IS NEGATIVE
;
; CASE OF ROUND TO NEAREST OR ZERO
;
        bra     EI0141           ; ELSE
EI0137:
;
; RETURN INFINITY FO PROPER SIGN
;
        leax    >INFIN+1,pcr     ; INFINITY CONSTANT
        leay    EXPR,u           ; DESTINATION
        ldb     #ARGSIZ-1
        lbsr    MOVE
;
EI0141:                          ; ENDIF
EI0136:                          ; ENDIF  CASE( ROUNDING MODE )
;
        rts                      ; RETURN
;
;
;  PROCEDURE CLROVF
;
;      CLEARS THE OVERFLOW FLAG IN TSTAT
;
CLROVF: equ     *
;
        lda     TSTAT,u          ; CLEAR OVERFLOW FLAG
        anda    #$FF-ERROVF
        sta     TSTAT,u
;
        rts                      ; RETURN
;
;
;  PROCEDURE  SETEXP
;
;       INSERTS LARGEST EXPONENT INTO THE EXPONENT FIELD OF THE RESULT
;
SETEXP: equ     *
;
        ldb     RPREC,u          ; DETERMINE PRECISION
        leax    MAXTBL,pcr       ; EXPONENT TABLE
        ldd     b,x
        subd    #01
        std     EXPR,u
;
        rts                      ; RETURN
;
;
;   PROCEDURE  MVRES
;
;      MOVES THE STACK FRAME ARGUMENT POINTED AT BY THE X-REG. TO
;   THE STACK FRAME RESULT
;
MVRES:  equ     *
;
        leay    RESULT,u         ; DESTINATION
        lbsr    FPMOVE
;
        rts                      ; RETURN
;
;
;   PROCEDURE  MVNRES
;
;      MOVES THE STACK FRAME ARGUMENT POINTED AT BY THE X-REG. TO
;   THE STACK FRAME RESULT AND MAKES THE RESULT NEGATIVE
;
MVNRES: equ     *
;
        leay    RESULT,u         ; DESTINATION
        lbsr    FPMOVE
        lda     #$80
        sta     SIGNR,u
;
        rts                      ; RETURN
;
;
;


;;; RNDEXEP.SA
;
; LINKING LOADER ROUTINES
;
;
;
; REVISION HISTORY:
;   DATE        PROGRAMMER     REASON
;
;  23.MAY.80    G. STEVENS     ORIGINAL
;  22.JUL.80    G. STEVENS     FIX UNDERFLOW FOR ZEROEX
;  30.JUL.80    G. WALKER      REALLY FIX UNDERFLOW
;  03.AUG.80    G. STEVENS     ROUND ZEROS BEYOND RPREC
;  21.AUG.80    G. STEVENS     SET UNF AND OVF FLAGS IN CHKUNF
;                              AND CHKOVF
;  21.AUG.80    G. STEVENS     SET INEXACT IF ROUNDING NEEDED
;  22.AUG.80    G. STEVENS     CHANGE CONDITIONALS IN CHKUNF&CHKOVF
;  25.AUG.80    G. STEVENS     CHANGE EXP. TABLE & CONDITIONAL IN CHKOVF
;
;
;*****************************************************************
;
;  SUBROUTINE ROUND
;
;   ROUND HANDLES THE ROUNDING OPERATIONS
; ON THE FLP RESULT. THE TYPE OF ROUNDING
; SUPPORTED INCLUDE:
;
;   RM - ROUND TO MINUS INFINITY
;   RN - ROUND TO PLUS INFINITY
;   RN - ROUND TO NEAREST
;   RZ - ROUND TO ZERO
;
;   THIS ROUTINE SUPPORTS ALL PRECISION
; FORMATS I.E. SINGLE, DOUBLE, EXTENDED
; AND EXTENDED WITH FORCED ROUNDING.
;
;
;BEGIN
;
; DECIDE PRECISION MODE
;
ROUND:  equ     *
;
        ldb     RPREC,u
;
; FIX UP THE STIKY BYTE
;
        lsrb                     ; HALF THE RETURNED PRECISION INDEX
        leay    >SFIX_RNDEXEP,pcr ; MASK TABLE FOR ROUND BITS
        lda     b,y              ; GET THE ROUND BIT MASK
        pshs    a                ; SAVE IT
;
; NOW FIND THE G-BIT OF THE FRACTION
;
        lslb
        lslb                     ; QUADRUPLE PRECISION INDEX
;
; POINT Y TO CORRECT POSITION IN THE OFFSET TABLE
;
        leay    >SINGLE,pcr
        leay    b,y
;
;
        ldb     0,y              ; OFFSET TO G-BYTE
        lda     b,x              ; GET G-BYTE
;
; PROCEED TO CORRECT THE STKIY BYTE BY ORING IN
; THE ROUND BITS IN THE FRACTION WITH THE STIKY
; BYTE.
;
        anda    0,s              ; CORRECT MASK IS ON THE STACK
        ora     STIKY,u
        sta     STIKY,u
        leas    1,s              ; CLEAN UP THE STACK
;
; NOW THAT THE PRECISION IS KNOWN AND THE STIKY
; BYTE HAS BEEN CORRECTED DECIDE IF ROUNDING IS
; NEEDED.
;
        lda     b,x              ; GET G-BYTE
        anda    1,y              ; GET G-BIT
        ora     STIKY,u          ; OR IN STIKY BYTE
;
;  IF ROUNDING IS NEEDED THEN CASE( ROUNDING MODE)
; TO DETERMINE DESIRED ROUNDING OERATIONS.
;
; IFCC NE
        beq     EI0142
        lda     TSTAT,u          ; SET INEXACT RESULT
        ora     #ERRINX
        sta     TSTAT,u
;
        lda     [PFPCB,u]        ; GET CONTROL WORD
        anda    #CTLRND          ; ISOLATE ROUNDING INFO
;
; CASE OF ROUND TO MINUS INFINITY
;
        cmpa    #RM              ; IF A,EQ,#RM
        bne     EI0143
;
; IF SIGN IS NEG., ADD 1 TO L
;
        lda     SIGN,x
; IFCC LT
        bge     EI0144
;
; GET OFFSET TO L BYTE(REG. B) AND THE ONE TO
; CONSTANT(REG. A).
;
        ldd     2,y
;
;
; PERFORM A MULTIPRECISION 1 TO L ADD
;
        bsr     MPADD
;
EI0144:                          ; ENDIF
;
; CASE OF ROUND TO PLUS INFINITY:
;
        bra     EI0145           ; ELSE
EI0143:
        cmpa    #RP              ; IF A,EQ,#RP
        bne     EI0146
;
; IF SIGN IS POS., ADD 1 TO L
;
        lda     SIGN,x
; IFCC GE
        blt     EI0147
;
; GET OFFSET TO L BYTE(REG. B) AND THE ONE TO
; CONSTANT(REG. A).
;
        ldd     2,y
;
;
; PERFORM A MULTIPRECISION 1 TO L ADD
;
        bsr     MPADD
;
EI0147:                          ; ENDIF
;
; CASE OF ROUND TO NEAREST:
;
        bra     EI0148           ; ELSE
EI0146:
        cmpa    #RN              ; IF A,EQ,#RN
        bne     EI0149
;
; IF G = 1 AND(R = S = 1 OR L = 1)THEN
; ADD 1 TO G
;
        ldb     0,y              ; GET OFFSET TO G BYTE
        lda     b,x              ; LOOK AT G BYTE
        anda    1,y              ; LOOK AT G BIT
; IFCC NE
        beq     EI0150
        lda     STIKY,u          ; LOOK AT STIKY BYTE
; IFCC EQ  R & S <> 0
        bne     EI0151
        ldb     2,y              ; GET OFFSET TO L BYTE
        lda     b,x              ; LOOK AT L BIT
        anda    3,y              ; CHECK L BIT
; IFCC EQ  L BIT <> 0
        bne     EI0152
        bra     NORND            ; EXIT ROUND PROCESS
;
EI0152:                          ; ENDIF
EI0151:                          ; ENDIF
;
; IF G( RS + L ) = 1  THEN ADD ONE THE G - BIT
;
; GET OFFSET TO G BYTE( REG. A ) AND THE ONE TO
; G CONSTANT( REG. B ).
;
        ldd     0,y
;
; PERFORM A MULTI PRECISION ONE TO G ADD
;
        bsr     MPADD
;
NORND:  equ     *
;
EI0150:                          ; ENDIF  G - BIT SET
EI0149:                          ; ENDIF  CASE OF RN
EI0148:                          ; ENDIF  CASE OF RP
EI0145:                          ; ENDIF  CASE OF RP
;
; FLUSH OUT STACK FRAME ARGUMENT BEYOND ITS PRECISION
;
        ldb     RPREC,u          ; PRECISION INDEX
        lbsr    CLRES            ; ZERO OUT PROCEDURE
;
; END OF CASE( ROUNDING MODE )
;
;
;
;
EI0142:                          ; ENDIF  ROUNDING NEEDED
;
;
        rts                      ; RETURN
;
;
; HERE IS A TABLE CONTAINING THE BYTE AND
; BIT LOCATIONS OF THE L AND G-BITS FOR
; THE VARIOUS PRECISION MODES. SUBROUTINE
; ROUND OPERATES AS A TABLE INTERPERTER
; USING THIS TABLE.
;
SINGLE: fcb     FRACT+3          ; BYTE OFFSET TO G
        fcb     BIT7             ; BIT LOCATION OF G
        fcb     FRACT+2          ; BYTE OFFSET TO L
        fcb     BIT0             ; BIT LOCATION OF L
;
DOUBLE: fcb     FRACT+6          ; BYTE OFFSET TO G
        fcb     BIT2             ; BIT LOCATION OF G
        fcb     FRACT+6          ; BYTE OFFSET TO L
        fcb     BIT3             ; BIT LOCATION OF L
;
EXTND:  fcb     FRACT+8          ; BYTE OFFSET TO G
        fcb     BIT7             ; BIT LOCATION OF G
        fcb     FRACT+7          ; BYTE OFFSET TO L
        fcb     BIT0             ; BIT LOCATION OF L
;
EXTFTS: fcb     FRACT+3          ; BYTE OFFSET TO G
        fcb     BIT7             ; BIT LOCATION OF G
        fcb     FRACT+2          ; BYTE OFFSET TO L
        fcb     BIT0             ; BIT LOCATION OF L
;
EXTFTD: fcb     FRACT+6          ; BYTE OFFSET TO G
        fcb     BIT2             ; BIT LOCATION OF G
        fcb     FRACT+6          ; BYTE OFFSET TO L
        fcb     BIT3             ; BIT LOCATION OF L
;
; HERE IS THE TABLE OF GET ROUND BIT MASKS
;
SFIX_RNDEXEP: fcb $7F            ; SINGLE
        fcb     BIT0+BIT1        ; DOUBLE
        fcb     $7F              ; EXTENDED
        fcb     $7F              ; EXT. FORCE TO SINGLE
        fcb     BIT0+BIT1        ; EXT. FORCE TO DOUBLE
;
;
;*****************************************************************
;
; SUBROUTINE  MPADD
;
;    MPADD PERFORMS A MULTI-PRECISION ADDITION
; OF AN 8-BIT OPERAND WITH THE SIGNIFICAND
; OF A FLOATING OPERAND. THE 8-BIT QUANTITY
; IS ADDED TO THE LSBYTE OF THE SIGNIFICAND
; WHICH IS SPECIFIED BY AN OFFSET PASSED IN
; IN THE B-REG. OVERFLOW CHECKING IS PROVIDED
; ASSUMING UNSIGNED OPERANDS. IF OVERFLOW DOES
; OCCUR THEN THE SIGNIFICAND IS RIGHT SHIFTED
; ONCE AND THE EXPONENT IS INCREMENTED.
;
;ON ENTRY:
;
;   B - CONTAINS THE 8-BIT OPERAND
;
;   X - POINTS TO THE ARGUMENT ON THE STACK FRAME
;
;   A - CONTAINS AN OFFSET TO THE LSBYTE OF THE
;       MULTI-PRECISION OPERAND.
;
;
;BEGIN
;
; ADD 8-BIT OPERAND TO LSBYTE OF OP2.
;
MPADD:  addb    a,x
        stb     a,x
        andb    #00              ; CLEAR B, SAVE CCR
;
; PROPAGATE CARRY TO HIGHER ORDER BYTES
; OF MULTIPRECISION OPERAND.
;
        rolb                     ; SAVE CARRY IN A
        deca
WH0153:
        cmpa    #FRACT           ; WHILE A,GE,#FRACT
        blt     EW0154
        tstb                     ; IFTST B,NE,0
        beq     EI0155
        addb    a,x              ; ADD IN CARRY
        stb     a,x
        andb    #00              ; CLEAR A
        rolb                     ; SAVE CARRY IN B
        deca
;
        bra     EI0156           ; ELSE
EI0155:
        lda     #FRACT-1         ; TERMINATE WHILE LOOP
EI0156:                          ; ENDIF
        bra     WH0153           ; ENDWH
EW0154:
;
;
;
; CHECK FOR OVERFLOW; IF SO THEN RIGHT SHIFT
; FRACTION AND INCREMENT EXPONENT.
;
        tstb                     ; IFTST B,NE,O
        beq     EI0157
        lda     #FRACT
WH0158:
        cmpa    0,y              ; WHILE A,LT,(0,Y)
        bge     EW0159
        rorb                     ; MOVE CARRY TO CC
        ror     a,x
        rolb                     ; SAVE CARRY IN B
        inca
        bra     WH0158           ; ENDWH
EW0159:
;
;
        ldd     EXP,x
; INCD
        incb
        bne     *+3
        inca
        std     EXP,x
;
EI0157:                          ; ENDIF
;
        rts                      ; RETURN
;
;
;
;
;****************************************************************
;
; SUBROUTINE ADBIAS
;
;   ADBIAS ADDS IN THE BIAS TO THE EXPONENT
; OF RESULT ON OVERFLOW. THE BIAS' ARE:
;
;         SINGLE = 192
;         DOUBLE = 1536
;       EXTENDED = 24576
;
;   ENTRY REQUIREMENTS:
;
;       U - CONTAINS POINTER TO STACK FRAME
;
;   ON EXIT:
;
;       A,B,X,- DESTROYED
;
;
; DETERMINE PRECISION MODE
;
ADBIAS: equ     *
;
        pshs    x,d              ; SAVE CALLERS REGS.
;
        ldb     RPREC,u
;
; GET BIAS FOR THE GIVEN PRECISION
;
        leax    >BITBL,pcr
        abx
;
; ADD BIAS TO EXPONENT
;
        ldd     EXPR,u
        addd    0,x
        std     EXPR,u
;
        puls    x,d,pc           ; RESTORE AND RETURN
;
;
;*****************************************************************
;
; SUBROUTINE  SUBIAS
;
;    SUBIAS SUBTRACTS THE BIAS FROM THE EXPONENT
; OF RESULT ON OVERFLOW. THE BIAS' ARE:
;
;          SINGLE = 192
;          DOUBLE = 1536
;        EXTENDED = 24576
;
; ENTRY REQUIREMENTS:
;
;    U - CONTAINS POINTER TO STACK FRAME
;
; ON EXIT:
;
;    A,B,X - DESTROYED
;
;
; DETERMINE PRECISION MODE
;
SUBIAS: equ     *
;
        pshs    x,d              ; SAVE CALLERS REGS.
;
        ldb     RPREC,u
;
; GET BIAS FOR GIVEN PRECISION MODE
;
        leax    >BITBL,pcr
        abx
;
; SUBTRATCT BIAS FROM EXPONENT RESULT
;
        ldd     EXPR,u
        subd    0,x
        std     EXPR,u
;
        puls    x,d,pc           ; RESTORE AND RETURN
;
;
; HERE IS A TABLE OF UNDERFLOW/OVERFLOW
; ADJUST BIASES.
;
BITBL:  fdb     192              ; SINGLE
        fdb     1536             ; DOUBLE
        fdb     24576            ; EXTENDED
        fdb     192              ; EXT. FORCE TO SINGLE
        fdb     1536             ; EXT. FORCE TO DOUBLE
;
;
;
;******************************************************************
;
; SUBROUTINE  CHKOVF
;
;   OVERFL TESTS A ROUNDED RESULT FOR AN
; OVERFLOW CONDITION. IF THE ROUNDED RESULT IS
; FINITE AND ITS EXPONENT IS TO LARGE FOR THE
; DESTINATION THEN OVERFLOW := TRUE; OTHERWISE
; OVERFLOW := FALSE.
;
; ENTRY REQUIREMENTS:
;
;  U - CONTAINS POINTER TO THE STACK FRAME
;
; EXIT REQUIREMENTS:
;
;  CC - Z BIT SET IF TRUE
;       Z BIT CLAERED IF FALSE
;
;   A,B,X - DESTROYED
;
;
; SEE IF EXPONENT IS FINITE
;
CHKOVF: equ     *
        ldd     EXPR,u           ; LOOK AT EXPONENT
        cmpd    #INFEX           ; IF D,NE,#INFEX
        beq     EI0160
;
; GET PRECISION MODE
;
        ldb     RPREC,u
;
; COMPARE EXPONENT RESULT TO MAX UNBIASED
; EXPONENT
;
        leax    >MAXTBL,pcr      ; MAX EXPONENT TABLE
        abx
        ldd     EXPR,u
        cmpd    0,x              ; IF D,GE,(0,X)
        blt     EI0161
        lda     TSTAT,u          ; SET OVEFLOW FLAG
        ora     #ERROVF
        sta     TSTAT,u
;
        orcc    #Z               ; OVERFLOW := TRUE
;
        bra     EI0162           ; ELSE
EI0161:
        andcc   #NZ              ; OVERFLOW := FALSE
;
EI0162:                          ; ENDIF
;
; IF EXPONENT WAS NOT FINITE TO BEGIN
; WITH RETURN OVERFLOW := FALSE
;
        bra     EI0163           ; ELSE
EI0160:
        andcc   #NZ              ; OVERFLOW := FALSE
;
EI0163:                          ; ENDIF
;
        rts                      ; RETURN
;
;
;******************************************************************
;
;  SUBROUTINE  CHKUNF
;
;    UNDRFL TESTS A ROUNDED RESULT FOR AN
; OVERFLOW CONDITION. IF THE RESULTS
; EXPONENT IS TOO SMALL FOR THE DESTINATION
; THEN UNDERFLOW := TRUE; OTHERWISE
; OVERFLOW := FALSE.
;
; ENTRY REQUIREMENTS:
;
;    U - CONTAINS POINTER TO THE STACK FRAME
;
; ON EXIT:
;
;    CC - Z BIT SET IF TRUE
;         Z BIT CLEARED IF FALSE
;
;    A,B,X - DESTROYED
;
;
;
; DETERMINE PRECISION MODE
;
CHKUNF: equ     *
;
        ldb     RPREC,u
        leax    >DNMTBL,pcr      ; MIN. EXPONENT TABLE
        abx
;
; IF EXPONENT NOT THAT OF A NORMAL ZERO THEN
; COMPARE EXPONENT RESULT TO MINIMUM UNBIASED
; EXPONENT.
;
        ldd     EXPR,u           ; EXPONENT OF RESULT
        cmpd    #ZEROEX          ; IF D,NE,#ZEROEX  CHECK AGAINST INTERNAL MIN.
        beq     EI0164
        cmpd    0,x              ; IF D,LT,(0,X)
        bge     EI0165
        lda     TSTAT,u          ; SET UNDERFLOW FLAG BYTE
        ora     #ERRUNF
        sta     TSTAT,u
;
        orcc    #Z               ; UNDERFLOW := TRUE
;
        bra     EI0166           ; ELSE
EI0165:
        andcc   #NZ              ; UNDERFLOW := FALSE
;
EI0166:                          ; ENDIF
;
        bra     EI0167           ; ELSE
EI0164:
        andcc   #NZ              ; UNDERFLOW := FALSE
;
EI0167:                          ; ENDIF
;
        rts                      ; RETURN
;
;


;;; OUTS.SA
;
; LINKING LOADER DEFINITIONS
;
;
;
; REVISION HISTORY:
;
;   DATE        PROGRAMMER     REASON
;
;  28.MAY.80    G. STEVENS &   ORIGINAL
;               G. WALKER
;  12.JUN.80    G. STEVENS     FIX NEGD IN BINDEC &
;                              V AS ARGUMENT TO SPCASE
;  16.JUN.80    G. STEVENS     RESTORE V AFTER RTS FROM SPCASE
;  17.JUL.80    G. WALKER      CODE SHRINK (XREF ONE, ETC.)
;  18.JUL.80    G. STEVENS     ADD NON DECIMAL PROCEDURE OUTNDC
;  05.AUG.80    G. STEVENS     ADD CODE TO HANDLE P ON OUTS
;  13.AUG.80    G. WALKER      SAVE BYTES BY USING 'ROUND' IN
;                                 BINSTR
;  21.AUG.80    G. STEVENS     REWORK LOG10X PART OF OUTS
;  26.AUG.80    G. STEVENS     CLEAR INX FLAG IN BDCNVT AND
;                              INVOKE ARG1UN IN SPCASE
;  27.AUG.80    J. BONEY       ADD CODE TO VALIDATE K
;  28.OCT.80    G. STEVENS     FIX STACK OFFSET IN BDCNVT
;  03.DEC.80    G. STEVENS     REMOVE LNORM CALL IN OUTS
;  03.DEC.80    G. STEVENS     INT PART OF PRELIM MANTISSA
;  14.DEC.80    G.WALKER       REMOVE CALL TO ROUND FROM BINSTR
;
;
;***************************************************
;
;    BCDUBL --
;       MULTIPLIES A BCD INTEGER BY 2 AND RETURNS ANY CARRY
;    OUT OF THE MOST SIGNIFICANT DIGIT IN THE CARRY FLAG.
;
;    ON ENTRY:
;        B = NUMBER OF DIGITS (PLUS SIGN) IN BCD NUMBER
;        X = POINTER TO BCD NUMBER
;
;    ON EXIT:
;        C FLAG = CARRY OUT OF MOST SIGNIFICANT DIGIT
;        D,X,Y,U,S ARE UNCHANGED.
;
;        OPERATION:
;        OBVIOUS.
;
;    LOCAL STORAGE:
;        NONE.
;
BCDUBL: equ     *
        pshs    d
        decb                     ; CHANGE BYTE COUNT TO INDEX
        clra                     ; INITIAL CARRY = 0
WH0168:
        cmpb    #1               ; WHILE B,GE,#1  LOOP FOR EACH BCD DIGIT
        blt     EW0169
        rora                     ; SET CARRY FROM PRECEDING DIGIT
        lda     b,x
        rola                     ; MULTIPLY DIGIT BY 2 AND INSERT
;                      CARRY
        bsr     ADJUST_OUTS      ; ADJUST FOR DECIMAL DIGIT
        decb                     ; NEXT DIGIT
        bra     WH0168           ; ENDWH
EW0169:
        rora                     ; PUT HIGH ORDER CARRY INTO CC-REG
;
        puls    d,pc
;**********************************************
;
;    BCDINC --
;        ADDS 1 TO A BCD INTEGER AND RETURNS THE
;    CARRY OUT OF THE MOST SIGNIFICANT DIGIT IN THE
;    CC-REG.
;
;    ON ENTRY:
;        B = NUMBER OF BYTES IN BCD NUMBER (PLUS SIGN)
;        X = POINTER TO BCD NUMBER
;
;    ON EXIT:
;        CC = CARRY OUT OF MOST SIGNIFICANT DIGIT
;        D,X,Y,U,S ARE UNCHANGED.
;
;    OPERATION:
;        OBVIOUS.
;
;    LOCAL STORAGE:
;        NONE.
;
BCDINC: equ     *
        pshs    d
        decb                     ; CHANGE BYTE COUNT TO INDEX
        lda     #1               ; SET INITIAL CARRY IN
WH0170:
        cmpa    #1               ; WHILE A,GE,#1
        blt     EW0171
        cmpb    #0               ; IF B,LE,#0
        bgt     EI0172
        bra     BINCXT           ; QUIT IF NO MORE CARRY
EI0172:                          ; ENDIF
        adda    b,x              ; ADD CARRY INTO DIGIT
        bsr     ADJUST_OUTS      ; ADJUST FOR DECIMAL DIGIT
        decb                     ; NEXT MOST SIGNIFICANT DIGIT
        bra     WH0170           ; ENDWH
EW0171:
;
BINCXT: equ     *
        rora                     ; PUT CARRY INTO CC-REGISTER
        puls    d,pc
;
;****************************************************
;
;    ADJUST --
;        THIS ROUTINE ADJUSTS THE UNSIGNED INTEGER IN
;    'A' TO LIE IN THE RANGE 0-9, AND STORES THE
;    RESULTING DECIMAL DIGIT INTO THE BCD STRING
;    POINTED TO BY X AND INDEXED BY B.
;    THE CARRY OUT OF THIS DIGIT IS RETURNED IN 'A'.
;
;    ON ENTRY:
;       A = DIGIT TO BE ADJUSTED
;       B = INDEX INTO BCD STRING
;       X = POINTER TO BCD STRING
;
;    ON EXIT:
;       A = CARRY OUT OF DIGIT
;       CC BASHED.
;       X,Y,U,S UNCHANGED.
;
;    LOCAL STORAGE:
;       NONE.
;
ADJUST_OUTS: equ *
        cmpa    #10              ; IF A,GE,#10
        blt     EI0173
        suba    #10
        sta     b,x              ; ADJUST DIGIT FOR 0<=D<=9
        lda     #1               ; AND SHOW CARRY OUT
        bra     EI0174           ; ELSE
EI0173:
        sta     b,x              ; DIGIT IS OK
        clra                     ; AND NO CARRY OUT
EI0174:                          ; ENDIF
        rts
;
;***************************************************
;
;    BINSTR --
;        CONVERTS THE INTEGER PART OF A BINARY FLOATING-
;    POINT NUMBER INTO A STRING OF BCD DIGITS.
;    IT IS ASSUMED THAT 'RPREC' IS SET TO 'EXTENDED PRECISION'
;    BEFORE BINSTR IS CALLED.
;
;    ON ENTRY:
;        B = COUNT OF DIGITS (PLUS SIGN) IN BCD ARRAY
;        X = POINTER TO BCD ARRAY
;        Y = POINTER TO INTERNAL FORMAT FP NUMBER
;
;    ON EXIT:
;        CC,A,B ARE DESTROYED.
;        X,Y,U,S ARE UNCHANGED.
;
;    OPERATION:
;        THE BINARY FP NUMBER IS DENORMALIZED TO PRODUCE A
;    64-BIT BINARY INTEGER IN THE MANTISSA.  THIS BINARY
;    INTEGER IS THEN CONVERTED TO A BCD INTEGER USING METHOD
;    '1B' ON PAGE 281 OF KNUTH, D.E. THE ART OF COMPUTER
;    PROGRAMMING. VOL. 2. SEMINUMERICAL ALGORITHMS. (READING,
;    MASS.: ADDISON-WESLEY), 1973.  THIS IS DONE BY MULTIPLYING
;    THE BCD INTEGER BY 2 FOR EACH ITERATION OF THE LOOP
;    AND ADDING ONE IF THE CORRESPONDING BIT OF THE BINARY
;    INTEGER IS ONE.
;        THE BCD INTEGER CANNOT OVERFLOW, BECAUSE IT REPRESENTS
;    AT MOST 17 DECIMAL DIGITS, WHICH CAN BE REPRESENTED IN
;    60 BINARY BITS.
;
;    SUBROUTINES CALLED:
;        BCDUBL -- MULTIPLIES A BCD INTEGER BY 2
;        BCDINC -- INCREMENTS A BCD INTEGER BY 1
;
;    LOCAL STORAGE:
;        BCDSIZ -- COUNT OF DIGITS (PLUS SIGN) IN BCD INT.
;        LOPCTR -- COUNT FOR DENORMALIZING LOOP
;        LOCSTK -- LOCAL STICKY BYTE FOR ROUNDING
;        BITNDX -- INDEX OF BINARY BIT FOR ACCUMULATING
;        BITMSK -- MASK FOR BIT BEING ACCUMULATED
;        CTLSAV -- SAVE OLD CONTROL BYTE FROM FPCB
;        TMPX   -- TEMP. SAVE X-REG
;
BCDSIZ: equ     0
LOPCTR: equ     1
LOCSTK: equ     2
BITNDX: equ     3
BITMSK: equ     4
CTLSAV: equ     5
TMPX_OUTS: equ  6
;
BINSTR: equ     *
        leas    -8,s             ; RESERVE LOCAL STORAGE
        stb     BCDSIZ,s         ; SAVE BCD INTEGER SIZE
        lda     SIGN,y
; IFCC LT
        bge     EI0175
        lda     #DMINUS_OUTS
EI0175:                          ; ENDIF
        sta     0,x              ; MOVE FP SIGN TO BCD
;
;    ZERO OUT BCD INTEGER
;
        lda     #0
        ldb     BCDSIZ,s
        decb
WH0176:
        cmpb    #1               ; WHILE B,GE,#1
        blt     EW0177
        sta     b,x
        decb
        bra     WH0176           ; ENDWH
EW0177:
;
;        DENORMALIZE FP NUMBER UNTIL IT HAS 71 BITS OF INTEGER
;    AND 1 BIT OF FRACTION IN THE MANTISSA.
;
        ldd     EXP,y
        cmpd    #-1              ; IF THERE ARE NO INTEGER BITS,
        blt     BINZER           ; SET RESULT TO ZERO
        stx     TMPX_OUTS,s      ; SAVE POINTER TO BCD BUFFER
        leax    0,y              ; POINT X TO FP NUMBER
        clr     STIKY,u
        subd    #63              ; CHANGE EXPONENT TO SHIFT COUNT
        coma                     ; MUST COMPLEMENT THE DIFFERENCE
        comb
        addd    #1
        lbsr    DENORM           ; DENORMALIZE FRACTION TO EXTENDED BOUNDARY
        leay    FRACT,x          ; GET FRACT OF OLD Y-REG
        ldx     TMPX_OUTS,s      ; AND OLD X-REG
;
;        LOOP TO ACCUMULATE THE 72 BINARY INTEGER BITS INTO THE
;    BCD INTEGER.
;
        lda     #0
        ldb     a,y
WH0178:
        cmpb    #0               ; WHILE B,EQ,#0
        bne     EW0179
        cmpa    #TYPE-FRACT-2    ; STOP AT EXTENDED BYTE BOUNDARY
        bgt     BNSNLP           ; END IF ALL ARE ZERO
        inca                     ; SKIP OVER ZERO BYTES OF MANTISSA
        ldb     a,y
        bra     WH0178           ; ENDWH
EW0179:
BNSNLP: equ     *
        ldb     #$80
        stb     BITMSK,s         ; START ACCUMULATING BIT7
;
;        NOW ACCUMULATE THE NON-ZERO BITS INTO BCD.
;          ('A' CONTAINS INDEX OF NON-ZERO BYTE.)
;
WH0180:
        cmpa    #TYPE-FRACT-2    ; WHILE A,LE,#TYPE-FRACT-2
        bgt     EW0181
        ldb     BCDSIZ,s
        lbsr    BCDUBL           ; MULTIPLY BCD BY TWO FOR THIS BIT
        ldb     a,y
        andb    BITMSK,s
        tstb                     ; IFTST B,NE,#0
        beq     EI0182
        ldb     BCDSIZ,s         ; THE BIT IS ONE, SO ADD IT IN
        lbsr    BCDINC
EI0182:                          ; ENDIF
        ror     BITMSK,s         ; MOVE TO NEXT BIT
; IFCC CS
        bcc     EI0183
        ror     BITMSK,s         ; IF NEEDED, MOVE TO NEXT BYTE
        inca
EI0183:                          ; ENDIF
        bra     WH0180           ; ENDWH
EW0181:
;
;        AND RETURN.
;
        leay    -FRACT,y
BINZER: leas    8,s
        rts
;
;
;
;
; PROCEDURE BDCNVT
;
;       BINDEC CONVERTS THE FLOATING- PT. NUMBER
; IN ARG2 TO A DECIMAL FORMAT AND STORES THE BCD
; REPRESENTATION AT THE ADDRESS CONTAINED IN THE
; FIRST 2 BYTES OF THE RESULTS FRECACTION.
;
; ON ENTRY:
;     U - STACK FRAME POINTER
;     S - STACK PIINOINTER
;
; ON EXIT:
;     U,S - UNCHANGED
;     CC,D,X,Y - ARE DESTROYED
;
; LOCAL EQUATES
;
DPLUS_OUTS: equ 00
DMINUS_OUTS: equ $0F
PINF:   equ     $0A
NINF:   equ     $0B
SNAN:   equ     $0C
STRSIZ: equ     26
;
; TEMPORARY STORAGE ON STACK
;
BCDADR: equ     0
NORM:   equ     BCDADR+2
SGNAR:  equ     NORM+1
CTLBYT: equ     SGNAR+1
FCN:    equ     CTLBYT+1
PINDEX: equ     FCN+1
RECNT:  equ     PINDEX+1
TV:     equ     RECNT+1
TEMP:   equ     0
;
;
BDCNVT: equ     *
;
; CREATE SPACE FOR LOCEAL STORAGE ON THE S STACK
;
        leas    -(TV+2),s
;
; SAVE ADDSRESS OF THE USERS BCD ARRAY PRESENTLY
; LOCATED IN FRACTR.
;
        ldx     FRACTR,u         ; ADDRESS OF BCD STRING
        stx     BCDADR,s
;
; REMEMBER SIGN OF ARG2 AND WHETHER OR NOT ARG2
; IS NORMALIZED
;
        leax    ARG2,u
        lda     FRACT,x          ; NORMALIZED INFO.
        ldb     SIGN,x           ; SIGN OT ARGUMENT
        std     NORM,s           ; TEMP LOCATION ON STACK
;
; TAKE ABSOLUTE VALUE OF THE INPUT; P := |ARG2|
;
        clr     SIGN,x
;
; CHECK FOR UNORMALIZED ZEROS AND RETURN A
; PROPERLY SIGNED STRING OF ZEROS.
;
        lbsr    TFRACT           ; TEST FRACTION
; IFCC EQ  UNNORMAL ZERO
        bne     EI0184
        lda     #TYZERO          ; TAG ARG2 AS A ZERO
        sta     TYPE2,u
        lbsr    OUTNDC           ; OUTPUT STRING OF ZEROS
;
        lbra    EXOUTS           ; EXIT OUTS PROCEDURE
;
EI0184:                          ; ENDIF
;
;  SAVE P ON THE STACK
;
        leas    -ARGSIZ,s        ; CREATE SPACE
        leay    0,s              ; DESTINATION
;
        lbsr    FPMOVE           ; MOVE A FLOATING NO.
;
; CHECK PRECISION AND TYPE TO DECIDE IF TO CONTINUE
; WITH PRESENT ALGORITHM AND IF SO HOW TO ASSESS
; THE LOG10(X) OF THE INPUT ARGUMENT.
;
        ldb     RPREC,u          ; CHECK PRECISION
        cmpb    #EXT             ; IF B,GE,#EXT  EXTENDED PRECISION
        blt     EI0185
        lbsr    LOG10X           ; LOG10X AS USUAL
;
        bra     EI0186           ; ELSE SINGLE  OR DOUBLE
EI0185:
        lda     ARGSIZ+NORM,s
; IFCC LT  NORMALIZED
        bge     EI0187
        lbsr    LOG10X           ; LOG10X AS USUAL
;
        bra     EI0188           ; ELSE NOT  NORMALIZED
EI0187:
        cmpb    #SIN             ; IF B,EQ,#SIN  SINGLE
        bne     EI0189
        leax    >SSMLOG,pcr      ; LOG10( SMALLEST NORM # SIN )
;
        bra     EI0190           ; ELSE DOUBLE
EI0189:
        leax    >DSMLOG,pcr      ; LOG10( SMALLEST NORM # DBL )
;
EI0190:                          ; ENDIF
        leay    ARG2,u
        lbsr    FPMOVE           ; MOVE LOG10X TO THE RESULT
;
EI0188:                          ; ENDIF  NORMALIZED
EI0186:                          ; ENDIF  EXTENDED
;
;* REMEMBER CURRENT ROUNDING MODE, FUNCTION CODE
; AND RPREC PRECISION INDEX.
;
        lda     [PFPCB,u]        ; CONTROL BYTE
        ldb     FUNCT,u          ; FUNCTION CODE
        std     ARGSIZ+CTLBYT,s  ; SAVE ON STACK
;
        ldb     RPREC,u          ; PRECISION INDEX
        stb     ARGSIZ+PINDEX,s  ; SAVE ON STACK
;
; SET RND MODE TO RZ AND RPREC TO EXT. AND
; FUNCTION CODE TO FCFIXS
;
        anda    #$FF-(CTLRND+CTLSIZ) ; REMOVE RND MODE AND PREC.
        ora     #RZ+PREXT        ; SET RZ AND EXT.
        sta     [PFPCB,u]        ; REPLACE CONTROL BYTE
;
        lda     #EXT
        sta     RPREC,u          ; REPLACE PRECISION INDEX
;
        lda     #FCFIXS
        sta     FUNCT,u          ; REPLACE FUNCTION INDEX
;
; CONVERT THE LOG10(P) TO A  BINARY INTEGER
;
        lbsr    FFIX             ; FLOATING TO INTEGER CONVERSION
;
; COMPUTE V := IFIX(Q)+1-K
;
        clr     TPARAM,u         ; K IN TPARAM+1
; VALIDATE K
        ldd     TPARAM,u
        cmpd    #MAXK            ; IF D,GT,#MAXK
        ble     EI0191
        lda     #7               ; INVALID OPERATION=7
        lbsr    IOPSET
        ldd     #MAXK            ; SET K TO MAX AND CONTINUE
        std     TPARAM,u
EI0191:                          ; ENDIF
        ldd     FRACTR,u         ; RESULT OF FFIX(Q)
        addd    #1
        subd    TPARAM,u
        std     ARGSIZ+TV,s      ; SAVE V ON STACK
;
; START OF ADJUSTMENT LOOP FOR W
;
; INITIALIZE COUNTER FOR NO. OF PASSES THROUGH LOOP
;
        clr     ARGSIZ+RECNT,s
;
GETW:   equ     *
;
;
; SET RND MOCE TO NEAREST
;
        lda     ARGSIZ+CTLBYT,s  ; ORIGINAL CONTROL BYTE
        anda    #$FF-(CTLRND+CTLSIZ) ; REMOVE ROUND INFO.
        ora     #RN+PREXT        ; INSERT NEW INFO.
        sta     [PFPCB,u]        ; REPLACE CONTROL BYTE
;
; IF V IS NEGATIVE  NEGATE V
;
        ldd     ARGSIZ+TV,s      ; GET V
; IFCC LT  V IS NEGATIVE
        bge     EI0192
        coma
        comb
        addd    #1
;
EI0192:                          ; ENDIF
;
; COMPUTE  10|V
;
        lbsr    PWRTEN
;
; MOVE 10|V TO ARG2 AND P TO ARG1; CHECK THE SIGN
; OF V, IF V IS POSITIVE COMPUTE W := P/10|V
; ELSE IF V IS NEGATIVE COMPUTE W:= P*10|V.
;
        leax    RESULT,u         ; SOURCE
        leay    ARG2,u           ; DESTINATION
;
        lbsr    FPMOVE           ; MOVE 10|V TP ARG2
;
        leax    TEMP,s           ; SOURCE
        leay    ARG1,u           ; DESTINATION
;
        lbsr    FPMOVE           ; MOVE P TO ARG1
;
; ZERO OUT STACK FRAME RESULT
;
        leax    RESULT,u
        ldb     #CLRALL          ; CLEAR ALL OF ARGUMENT
        lbsr    CLRES
;
; CHECK SIGN OF V
;
        lda     ARGSIZ+TV,s      ; SIGN OF V
; IFCC GE  SIGN POSITIVE
        blt     EI0193
        lbsr    FDIV             ; FLOATING DIVIDE
;
        bra     EI0194           ; ELSE SIGN  NEGATIVE
EI0193:
        lbsr    FMUL             ; FLOATING MULTIPLY
;
EI0194:                          ; ENDIF
;
; RESORE ORIGINAL ROUND MODE
;
        lda     ARGSIZ+CTLBYT,s  ; ORIGINAL CONTROL BYTE
        sta     [PFPCB,u]        ; RESTORE CONTROL BYTE
;
; RESTORE ORIGINAL SIGN AND TAKE THE INTEGER PART
;
        leax    RESULT,u         ; PRELIMINARY MANTISSA
        leay    ARG2,u           ; INPUT TO INT PART
        lbsr    FPMOVE           ; MOVE MANTISSA TO ARG2
;
        lda     ARGSIZ+SGNAR,s   ; ORIGINAL SIGN
        sta     SIGN,y
;
        lbsr    GETINT           ; TAKE INTEGER PART
;
        clr     SIGNR,u          ; CLEAR SIGN
;
; CHECK SPECIAL CASES
;
        lda     ARGSIZ+NORM,s    ; PUT NORM INFO IN TYPE BYTE
        sta     TYPER,u
;
        ldd     ARGSIZ+TV,s      ; V IS ARGUMENT TO CHEKW
;
        bsr     CHEKW            ; SPECIAL CASE CHECKER/HANDLER
;
; REPLACE V WITH POSSIBLY UPDATED VALUE
;
        std     ARGSIZ+TV,s
;
; IF THE CARRY IS SET AND IF THE VALUE WAS ORIGINALLY
; NORMALIZED AND HAS NOT GONE THROUGH THE ADJUSTMENT
; PROCEDURE THEN RECALCULATE W.
;
; IFCC CS  W FAILS CHECK W PROCEDURE
        bcc     EI0195
        inc     ARGSIZ+RECNT,s   ; KEEP COUNT OF # OF TIMES FAILED
        lda     ARGSIZ+NORM,s    ; CHECK NORMALIZATION OF ARG2
; IFCC LT  ARG2 NORMALIZED
        bge     EI0196
        lda     ARGSIZ+RECNT,s   ; CHECK COUNT
        cmpa    #01              ; IF A,LE,#01  FIRST PASS
        bgt     EI0197
        bra     GETW             ; RECALCULATE W
;
EI0197:                          ; ENDIF
;
        bra     EI0198           ; ELSE ARG2  NOT NORMALIZED
EI0196:
        bra     GETW             ; RECALCULATE
;
EI0198:                          ; ENDIF
EI0195:                          ; ENDIF
;
; CLEAR TEMP LOCATION OF P FROM THE STACK
;
        leas    ARGSIZ,s
;
; CONVERT W AND V TO BCD STRINGS I AND E RESPECTIVELY
;
; CONVERT W TO I
;
;
; SET SIGN OF W TO THAT OF ORIGINAL ARGUMENT
;
        lda     SGNAR,s          ; SIGN ORIGINAL ARGUMENT
        sta     SIGNR,u
;
        leay    RESULT,u         ; W IN INTERNAL FORMAT
        ldx     BCDADR,s         ; ADDRESS OF BCD ARRAY
        leax    SF,x             ; POINT TO BCD FRACTION
        ldb     #SIGDIG+1        ; LENGHT OF BCD FRACTION+1
;
        lbsr    BINSTR           ; BINARY TO STRING CONVERSION
;
; CONVERT V TO E
;
; KLUDGE UP V AS A FLOATING OPERAND
;
; ZERO OUT RESULT ON THE STACK FRAME
;
        leay    RESULT,u
        clrb
WH0199:
        cmpb    #ARGSIZ          ; WHILE B,LT,#ARGSIZ
        bge     EW0200
        clr     b,y
        incb
;
        bra     WH0199           ; ENDWH
EW0200:
;
        clr     SIGN,y           ; ASSUME SIGN POSITIVE
        ldd     TV,s             ; GET V
; IFCC LT  V IS NEGATIVE
        bge     EI0201
        coma
        comb
        addd    #1
;
        com     SIGN,y           ; SET SIGN NEGATIVE
;
EI0201:                          ; ENDIF
;
        std     FRACT,y          ; INSERT INTO FRACTION OF ARG1
        ldd     #EXPSIZ-1        ; INSET CORRECT EXPONENT
        std     EXP,y
;
        ldx     BCDADR,s         ; ADDRESS OF BCD ARRAY
        ldb     #EXPDIG+1        ; SIZE OF BCD EXP.+SIGN
;
        lbsr    BINSTR           ; BINARY TO STRING CONVERSION
;
; SET P ( NO. OF DIGITS TO THE RIGHT OF THE DECIMAL PT.)
; TO ZERO.
;
        clr     POFF,x           ; CLEAR P FIELD IN BCD STRING
;
EXOUTS: equ     *                ; OUTS EXIT POINT .
;
;
        lda     TSTAT,u
        anda    #$FF-ERRINX      ; CLEAR POSSIBLE INEXACT RESULT FLAG
        sta     TSTAT,u
;
; REMOVE TEMPS FROM STACK
;
        leas    (TV+2),s
;
        rts
;
;
; PROCEDURE  CHEKW
;
;       CHEKW HANDLES ADJUSTING W FOR THE FOLLOWING
; SPECIAL CASES WHEN DOING A BINARY TO DECIMAL
; CONVERSION. THE SPECIAL CASES ARE:
;
;  1) IF W = 10|K , THEN INCREMENT V AND DIVIDE
;     W BY 10( EXACTLY )
;
;  2) IF W >= (10|K)+1 , THEN INCREMENT V AND
;     RECALCULATE W.
;
;  3) IF W <= (10|(K-1))-1 , THEN DECREMENT V
;     AND RECALCULATE W.
;
; ON ENTRY: X - POINTS TO W ON THE STACK FRAME
;           D - CONTAINS V
;
; ON EXIT: X - POINTS TO W ON THE STACK FRAME
;          D - CONTAINS UPDATED VALUE OF V
;
;
; LOCAL EQUATES FOR TEMPS ON S STACK
;
TK:     equ     0
FUNC:   equ     TK+2
REFLG:  equ     FUNC+1
OKFLG:  equ     REFLG+1
TMPW:   equ     OKFLG+1
TVSPC:  equ     TMPW+ARGSIZ      ; TEMPORARY V
;
CHEKW:  equ     *
;
        pshs    x,d              ; SAVE CALLERS REGS.
;
; SAVE W ON THE STACK
;
        leas    -ARGSIZ,s        ; CREATE SPACE
;
        leax    RESULT,u         ; SOURCE
        leay    0,s              ; DESTINATION
        lbsr    FPMOVE           ; MOVE W TO TEMP
;
; CREATE SPACE FOR TEMPS OM THE STACK
;
        leas    -(OKFLG+1),s
;
; INITIALIZE FLAGS; $00=TRUE, $FF=FALSE
;
        clr     OKFLG,s          ; W IS OK FLAG  SET TRUE
        lda     #FALSE           ; W NEEDS RECALCULATING SET FALSE
        sta     REFLG,s
;
; TEMPORARILY CHANGE FUNCTION CODE TO PREDICATE
; COMPARE AND PRECISION TO EXTENDED.
;
        lda     FUNCT,u          ; GET FUNCTION CODE
        sta     FUNC,s           ; SAVE IT
        lda     #FCPCMP          ; REPLACE WITH
        sta     FUNCT,u          ; PREDICATE COMPARE
;
        lda     #EXT             ; EXTENDED RPREC INDEX
        sta     RPREC,u
;
; SAVE K SINCE TPARAM NEEDED FOR COMPARE
;
        ldd     TPARAM,u         ; GET K
        std     TK,s             ; SAVE IT
;
; CASE 1:  W = 10|K
;
; CALCULATE 10|K
;
        lbsr    PWRTEN
;
; MOVE 10|K TO ARG2
;
        leax    RESULT,u         ; SOURCE
        leay    ARG2,u           ; DESTINATION
        lbsr    FPMOVE
;
; MOVE W TO ARG1
;
        leax    TMPW,s           ; SOURCE
        leay    ARG1,u           ; DESTINATION
        lbsr    FPMOVE
;
; COMPARE W TO 10|K
;
        ldx     >CASE1,pcr       ; SET UP PARAMETERS
        stx     TPARAM,u
;
        lbsr    ARG1UN
;
; IF W = 10|K THEN DECREMENT K AND RECALCULATE
; 10|K  AND INCREMENT V.
;
        lda     FRACTR,u         ; RESULT OF THE COMPARE
; IFCC EQ  W = 10|K
        bne     EI0202
        ldd     TK,s             ; GET K
; DECD DECREMENT  K
        tstb
        bne     Z00851
        deca
Z00851: decb
;
        lbsr    PWRTEN           ; RECALCULATE W
;
        ldd     TVSPC,s          ; INCREMENT V
; INCD
        incb
        bne     *+3
        inca
        std     TVSPC,s
;
        lda     #FALSE           ; SET OK FLAG FALSE
        sta     OKFLG,s
;
        lbra    EXITSP
;
EI0202:                          ; ENDIF
;
;
; CASE 2:  W >= (10|K)+1
;
; ASSUME 10|K STILL IN ARG2
;
; PUT 1 IN ARG1
;
        leax    >ONE,pcr         ; FLOATING ONE CONSTANT
        leay    ARG1,u           ; DESTINATION
        lbsr    FPMOVE
;
        lbsr    FADD             ; COMPUTE (10|K)+1
;
; MOVE (10|K)+1 T0 ARG2
;
        leax    RESULT,u         ; SOURCE
        leay    ARG2,u           ; DESTINATION
        lbsr    FPMOVE
;
; MOVE W TO ARG1
;
        leax    TMPW,s           ; SOURCE, TEMP W
        leay    ARG1,u           ; DESTINATION
        lbsr    FPMOVE
;
; COMPARE W TO (10|K)+1
;
        ldx     >CASE2,pcr       ; SET UP PREDICATES
        stx     TPARAM,u
;
        lbsr    ARG1UN
;
; IF W >= (10|K)+1 THEN INCREMENT V AND
; RECALCULATE W.
;
        lda     FRACTR,u         ; RESULT OF THE COMPARE
; IFCC EQ  W >= (10|K)+1
        bne     EI0203
        ldd     TVSPC,s          ; INCREMENT V
; INCD
        incb
        bne     *+3
        inca
        std     TVSPC,s
;
        clr     REFLG,s          ; SET RECALCULATE FLAG TRUE
        lda     #FALSE           ; SET OK FLAG FALSE
        sta     OKFLG,s
;
        bra     EXITSP
;
EI0203:                          ; ENDIF
;
; CASE 3:  W <= (10|(K-1))-1
;
; CALCULATE  (10|(K-1))-1
;
        ldd     TK,s             ; GET K
; DECD DECEEMENT  K
        tstb
        bne     Z00881
        deca
Z00881: decb
;
        lbsr    PWRTEN           ; CALCULATE 10|(K-1)
;
; MOVE 10|(K+1) TO ARG1
;
        leax    RESULT,u         ; SOURCE
        leay    ARG1,u           ; DESTINATION
        lbsr    FPMOVE
;
; MOVE ONE TO ARG2
;
        leax    >ONE,pcr         ; SOURCE
        leay    ARG2,u           ; DESTINATION
        lbsr    FPMOVE
;
        lbsr    FSUB             ; CALCULATE  (10|(K-1))-1
;
; MOVE  (10|(K-1))-1 TO ARG2
;
        leax    RESULT,u         ; SOURCE
        leay    ARG2,u           ; DESTINATION
        lbsr    FPMOVE
;
; MOVE W TO ARG1
;
        leax    TMPW,s           ; START OF TEMP W
        leay    ARG1,u           ; DESTINATION
        lbsr    FPMOVE
;
; COMPARE W TO (10|(K-1))-1
;
        ldx     >CASE3,pcr       ; SET UP PREDICATES
        stx     TPARAM,u
;
        lbsr    ARG1UN
;
; IF W <= (10^(K-1))-1 AND ARG2 WAS ORIGINALLY
; UNNORMALIZED THEN DECREMENT V AND RECALCULATE
; W.
;
        lda     FRACTR,u         ; RESULT OF COMPARE
; IFCC EQ  W <=  (10|(K-1))-1
        bne     EI0204
        lda     TMPW+TYPE,s      ; NORM. INFO IN TYPE BYTE
; IFCC LT  W NORMALIZED
        bge     EI0205
        ldd     TVSPC,s          ; DECREMENT V
; DECD
        tstb
        bne     Z00891
        deca
Z00891: decb
        std     TVSPC,s
;
        clr     REFLG,s          ; SET RECALCULATE W FLAG TRUE
        lda     #FALSE           ; SET OK FLAG FALSE
        sta     OKFLG,s
;
EI0205:                          ; ENDIF
EI0204:                          ; ENDIF
;
;
EXITSP: equ     *
;
; RESTORE FUNCTION CODE
;
        lda     FUNC,s
        sta     FUNCT,u
;
        ldd     TK,s
        std     TPARAM,u
;
; CHECK TO SEE IF ANY OF THE SPECIAL CASES WERE
; MET; IF NOT THEN W IS OK AND SHOULD BE RETURNED
; IN THE STACK FRAME RESULT.
;
        lda     OKFLG,s          ; FLAG TRUE IF ALL TESTS FAIL
; IFCC EQ  W IS OK
        bne     EI0206
        leax    TMPW,s           ; SOURCE
        leay    RESULT,u         ; DESTINATION
        lbsr    FPMOVE           ; MOVE W TO THE RESULT
;
EI0206:                          ; ENDIF  W IS OK
;
; SET CARRY APPROPRIATELY DEPENDING ON WHETHER
; OR NOT RECALCULATION OF W  IS NECCESSARY.
;
        lda     REFLG,s
        coma                     ; REMEMBER  TRUE = 00
        rora
;
; CLEAN UP STACK
;
        leas    ARGSIZ+OKFLG+1,s
;
        puls    x,d,pc           ; RESTORE AND RETURN
;
; PREDICATE EQUATES
;
CASE1:  fdb     $0422
CASE2:  fdb     $0C22
CASE3:  fdb     $0622
;
; SMALL LOG10(X) CONSTANTS
;
SSMLOG: fcb     $80,00,$05,$98,$EC,$59
        fcb     $4F,$F1,$D8,$57,$AA,00
        fcb     TYNORM
;
DSMLOG: fcb     $80,00,$08,$99,$FA,$12
        fcb     $5E,$5A,$91,$03,$9B,00
        fcb     TYNORM
;
;
;
;
;
;**********************************************************
;
;  PROCEDURE OUTNDC
;
;         HANDLES OUTPUTING OF NON-DECIMAL STRINGS
; AND ZEROS . THE NON-DECIMAL STRINGS ARISE WHEN
; A BINARY TO DECIMAL CONVERSION IS PERFORMED ON
; A NAN OF A +/- INFINITY.
;
; ON ENTRY: ARG2 IS THE INPUT ARGUMENT
;           TYPE BYTE IS SET CORRECTLY
;           U - STACK FRAME POINTER
;
; ON EXIT: BCD STINGS FIST LOCATION CONTAINS
;          SPECIAL CODE REPRSENTING +/-
;          INFINITY OR A NAN
;          IF A NAN THE NEXT 4 BYTES IN THE
;          STRING CONTAIN THE NAN ADDRESS.
;          U - UNCHANGED
;          D,X,Y - DESTROYED
;
OUTNDC: equ     *
;
; ZERO OUT BCD STRING
;
        ldx     FRACTR,u         ; GET ADDRESS OF STRING
        lda     #STRSIZ
WH0207:
        cmpa    #0               ; WHILE A,GT,#0
        ble     EW0208
        deca
        clr     a,x
;
        bra     WH0207           ; ENDWH
EW0208:
;
; DECIDE WHICH TO TAKE
;
        lda     TYPE2,u          ; CHECK TYPE
        cmpa    #TYINF           ; IF A,EQ,#TYINF  TYPE INFINITY
        bne     EI0209
        lda     SIGN2,u          ; CHECK SIGN
; IFCC GE  SIGN POSITIVE
        blt     EI0210
        lda     #PINF            ; SIGNAL POSITIVE INFINITY

;
        bra     EI0211           ; ELSE
EI0210:
        lda     #NINF            ; SIGNAL MINUS INFINITY
;
EI0211:                          ; ENDIF
        sta     0,x
;
        bra     EI0212           ; ELSE
EI0209:
        cmpa    #TYNAN           ; IF A,EQ,#TYNAN  TYPE NAN
        bne     EI0213
        lda     #SNAN            ; SIGANL NAN
        sta     0,x
;
; ALIGN NAN ADDRESS WITH BYTE BOUNDARY
;
        leay    FRACT2,u
        ldb     #2
WH0214:
        cmpb    #0               ; WHILE B,GT,#0
        ble     EW0215
; LSHIFT 0,Y,3
;
;
;  THIS MACRO DOES A LEFT SHIFT ON A MULTI-
; PRECISION OPERAND THAT IS UP TO 10 BYTES
; LONG, WHOSE MOST SIG. BYTE IS POINTED TO
; BY EITHER 0FF,X , OFF,Y , OR OFF,U; WHERE
; "OFF" IS A CONSTANT OFFSET SPECIFIED UPON
; INVOCATION OF THE MACRO. THE CARRY IS SHIFTED
; IN FROM THE LEFT.
;
; TO INVOKE LSHIFT:
;
;     LSHIFT  <"0FF">,< X,Y OR U >,< BYTE LENGTH >
;
; CHECK FOR PROPER NO. OF ARGUMENTS
;
;
; CHECK FOR PROPER POINTER REG.( X OR Y )
;
;
; CHECK NO. OF BYTES ARGUMENT; MUST BE > 0
; AND <= 10.
;
;
;
; START CODE GENERATION
;
        rol     (0)+(3)-1,y
        rol     (0)+(3)-2,y
        rol     (0)+(3)-3,y
;
;
        decb
;
        bra     WH0214           ; ENDWH
EW0215:
;
; INSERT NAN ADRESS INTO BCS STRING
;
        clrb
WH0216:
        cmpb    #EXPDIG          ; WHILE B,LT,#EXPDIG
        bge     EW0217
        incb
        lda     0,y              ; GET MSBYTE OF ADDRESS
        lsra
        lsra
        lsra
        lsra
        sta     b,x              ; INSERT A HEX CHAR.
;
        incb
        lda     0,y
        anda    #$0F
        sta     b,x              ; INSERT A HEX CHAR.
;
        leay    1,y              ; INCREMENT POINTER
;
        bra     WH0216           ; ENDWH
EW0217:
;
        bra     EI0218           ; ELSE
EI0213:
        cmpa    #TYZERO          ; IF A,EQ,#TYZERO  TYPE ZERO
        bne     EI0219
        lda     SIGN2,u          ; CHECK SIGN
; IFCC GE  POSITIVE
        blt     EI0220
        lda     #DPLUS_OUTS
;
        bra     EI0221           ; ELSE NEGATIVE
EI0220:
        lda     #DMINUS_OUTS
;
EI0221:                          ; ENDIF
        sta     SF,x             ; INSERT CORRECT SIGN
;
EI0219:                          ; ENDIF
EI0218:                          ; ENDIF
EI0212:                          ; ENDIF
;
        rts                      ; RETURN


;;; INTFLT.SA
;
; LINKING LOADER DEFINITIONS
;
;
;
; REVISION HISTORY:
;   DATE        PROGRAMMER       REASON
;
;  23.MAY.80    GREG STEVENS     ORIGINAL CREATION
;  12.JUN.80    G.STEVENS        FIX & OPT. INTEGER
;  04.AUG.80    G. STEVENS       FIX ALL INVOKATIONS OF ROUND
;  06.AUG.80    G. STEVENS       FIX FFIX FOR ZERO AND CCREG
;  07.AUG.80    G. STEVENS       ADD FIXZER & FIX FIXNAN
;  11.AUG.80    G. STEVENS       CHANGE FIXNAN
;  13.AUG.80    G. STEVENS       ADD UTILITY HOOKS IN INTEGER
;  08.OCT.80    G. STEVENS       "GETINT" NOW IGNORES UNNRM ZEROS
;  09.OCT.80    G. STEVENS       "GETINT" INVOKES FPMOVE VS MOVE
;
;******************************************************************
;
;  HERE IS THE FUNCTION FCFIX WHICH TAKES A
; F.P. NUMBER AND CONVERTS IT TO A SIGNED BINARY
; INTEGER.
;
;
; PROCEDURE FFIX
;
;  FFIX CONVERTS A F.P. VALUE TO A BINARY INTEGER
; THE RESULT CAN BE EITHER A 16 OR 32 BIT SIGNED
; VALUE. IF THE RESULT OF THE CONVERSION WILL NOT
; FIT INTO THE DESTINATION THEN THE LARGEST INTEGER
; IS RETURNED.
;
;
;
FFIX:   equ     *
;
; GET THE INTEGER PART OF THE FLOATING OPERAND
;
        lbsr    GETINT
;
; CONVERT INTEGER PART TO A BINARY INTEGER
;
        lda     FUNCT,u
        cmpa    #FCFIXS          ; IF A,EQ,#FCFIXS
        bne     EI0222
        leax    >SINTSZ,pcr
;
        bra     EI0223           ; ELSE
EI0222:
        leax    >DINTSZ,pcr
;
EI0223:                          ; ENDIF
;
; IF THE ARGUMENT HAS NO INTEGER PART JUST RETURN
; ZERO AS THE  BINARY INTEGER.
;
        ldd     EXPR,u
        cmpd    #0               ; IF D,LT,#0  NO INTEGER PART
        bge     EI0224
; MOVD #0,(FRACTR,U)
        ldd     #0
        std     FRACTR,u
; MOVD #0,(FRACTR+2,U)
        ldd     #0
        std     FRACTR+2,u
;
        lda     CCREG,u          ; SET Z BIT IN CCREG
        ora     #Z
        anda    #($FF-(N+V+C))
        sta     CCREG,u
;
        bra     EI0225           ; ELSE
EI0224:
;
; IF THE EXPONENT OF THE ARGUMENT IS LARGER
; THAN THE INTEGER SIZE IN BITS THEN RETURN
; THE LARGEST POSSIBLE INTEGER OF THE CORRECT
; CORRECT SIZE.
;
        cmpd    0,x              ; IF D,GE,(0,X)  EXPONENT TOO BIG
        blt     EI0226
        bsr     BIGINT
;
; ELSE IF THE EXPONENT IS SUCH THAT THE INTEGER
; WILL FIT INTO THE DESIRED DESTINATION THEN
; RIGHT SHIFT THE EXPONENT UP AGAINST THE
; PROPER BYTE BOUNDARY.
;
        bra     EI0227           ; ELSE EXPONENT  0 K
EI0226:
        leay    FRACTR,u
WH0228:
        cmpd    0,x              ; WHILE D,LT,(0,X)
        bge     EW0229
        andcc   #NC              ; CLEAR CARRY
; RSHIFT 0,Y,4
;
;
;  THIS MACRO DOES A RIGHT SHIFT ON A MULTI-
; PRECISION OPERAND THAT IS UP TO 10 BYTES
; LONG, WHOSE MOST SIG. BYTE IS POINTED TO
; BY EITHER 0FF,X , OFF,Y , OR OFF,U; WHERE
; "OFF" IS A CONSTANT OFFSET SPECIFIED UPON
; INVOCATION OF THE MACRO. THE CARRY IS SHIFTED
; IN FROM THE RIGHT.
;
;
; TO INVOKE RSHIFT:
;
;     RSHIFT  <"OFF">,< X, Y OR U >,< BYTE LENGTH >
;
; CHECK FOR PROPER NO. OF ARGUMENTS
;
;
; CHECK FOR PROPER POINTER REG.( X , Y OR U )
;
;
; CHECK NO. OF BYTES ARGUMENT; MUST BE > 0
; AND <= 10.
;
;
;
; START CODE GENERATION
;
        ror     0,y
        ror     (0)+1,y
        ror     (0)+2,y
        ror     (0)+3,y
;
;
; INCD
        incb
        bne     *+3
        inca
;
        bra     WH0228           ; ENDWH
EW0229:
        lda     CCREG,u          ; CLEAR BITS IN CCREG
        anda    #($FF-(N+C+V+Z))
;
; NOW CHECK THE SIGN OF THE ARGUMENT AND POSSIBLY
; TAKE THE TWO'S COMPLEMENT OF THE RESULT SINCE
; ORIGINALLY THINGS WERE SIGN AND MAGNITUDE.
;
        ldb     ARG2,u
; IFCC LT  SIGN NEGATIVE
        bge     EI0230
        com     0,y
        com     1,y
        com     2,y
        neg     3,y
        bcs     OUTFIX_INTFLT
        inc     2,y
        bne     OUTFIX_INTFLT
        inc     1,y
        bne     OUTFIX_INTFLT
        inc     0,y
;
;
OUTFIX_INTFLT: equ *
;
        ora     #N               ; SET N BIT IN CCREG
;
EI0230:                          ; ENDIF  SIGN NEGATIVE
        sta     CCREG,u          ; REPLACE CCREG
;
EI0227:                          ; ENDIF  EXPONENT TOO LARGE
;
EI0225:                          ; ENDIF  NO INTEGER PART
;
;
        rts                      ; RETURN
;
; SIZE TABLE
;
SINTSZ: fdb     15
DINTSZ: fdb     31
;
;
;
;
;******************************************************************
;
; PROCEDURE  BIGINT
;
;   BIGINT HANDLES A FFIX, FLOATING TO BINARY INTEGER
; CONVERSION WHEN THE ARGUMENT IS INFINITY OR THE
; PASSED F.P. VALUE IS TO BIG TO FIT INTO THE DESTINATION.
; THE INTEGER IS SET AS BELOW.
;
;      SHORT POSITIVE    32767
;      SHORT NEGATIVE   -32768
;      LONG POSITIVE    2,147,483,647
;      LONG NEGATIVE   -2,147,483,648
;
;
;    ON ENTRY: U IS THE STACK FRAME POINTER
;
;    ON EXIT: FIRST TWO OR FOUR BYTES OF THE FRACTION
;             CONTAIN THE BINARY INTEGER.
;
;
BIGINT: equ     *
;
; CHECK THE SIGN OF THE ARGUMENT TO SEE WHETHER TO
; RETURN A LARGE POSITIVE OR LARGE NEGATIVE NUMBER.
;
        ldb     CCREG,u          ; PREPARE TO SET CCREG PROPERLY
        andb    #($FF-(N+C+Z))
        orb     #V
        stb     CCREG,u
;
        lda     ARG2,u           ; CHECK SIGN
; IFCC GE  SIGN POSITIVE
        blt     EI0231
; MOVD (LPINT,PCR),(FRACTR,U)
        ldd     >LPINT,pcr
        std     FRACTR,u
;
; MOVD (LPINT+2,PCR),(FRACTR+2,U)
        ldd     >LPINT+2,pcr
        std     FRACTR+2,u
;
; ELSE IF SIGN NEGATIVE RETURN A LARGE NEGATIVE NUMBER
;
        bra     EI0232           ; ELSE SIGN  NEGATIVE
EI0231:
        ldb     CCREG,u
        orb     #N
        stb     CCREG,u
; MOVD (LNINT,PCR),(FRACTR,U)
        ldd     >LNINT,pcr
        std     FRACTR,u
;
; MOVD (LNINT+2,PCR),(FRACTR+2,U)
        ldd     >LNINT+2,pcr
        std     FRACTR+2,u
;
EI0232:                          ; ENDIF  SIGN POSITIVE
;
; SET INTEGER OVERFLOW BIT IN MAIN STATUS
;
        lda     TSTAT,u
        ora     #ERRIOV
        sta     TSTAT,u
;
;
        rts                      ; RETURN
;
; INREGER CONSTANTS
;
LPINT:  fdb     $7FFF,$FFFF
LNINT:  fdb     $8000,0000
;
;
;
;
;******************************************************************
;
; PROCEDURE  FIXNAN
;
;    FIXNAN HANDLES A FFIX, FLOATING TO BINARY INTEGER
; CONVERSION WHEN THE ARGHUMENT IS A NAN. INVALID
; OPERATION (IOP = 3) IS SIGNALED AND THE NAN
; ADDRESS IS RETURNED IN THE PLACE OF THE INTEGER.
;
;  ON ENTRY: U IS THE STACK FRAME POINTER
;
;  ON EXIT: THE FIRST TWO BYTES OF THE FRACTION CONTAIN
;          THE NAN ADDRESS.
;
;
FIXNAN: equ     *
;
;
; SIGNAL INVALIS OPERATION (IOP = 3)
;
        ldd     #(256*ERRIOP)+3  ; IOP CODE & IOP FLAG
        std     TSTAT,u          ; SECONDARY STATUS
;
; RETURN THE NAN ADDRESS
;
        leax    ARG2,u           ; SOURCE
        leay    RESULT,u         ; DESTINATION
        lbsr    FPMOVE
        andcc   #NC              ; CLEAR CARRY
; LSHIFT FRACT,Y,3  SHIFT ADDRESS TO NEAREST BYTE BOUNDARY
;
;
;  THIS MACRO DOES A LEFT SHIFT ON A MULTI-
; PRECISION OPERAND THAT IS UP TO 10 BYTES
; LONG, WHOSE MOST SIG. BYTE IS POINTED TO
; BY EITHER 0FF,X , OFF,Y , OR OFF,U; WHERE
; "OFF" IS A CONSTANT OFFSET SPECIFIED UPON
; INVOCATION OF THE MACRO. THE CARRY IS SHIFTED
; IN FROM THE LEFT.
;
; TO INVOKE LSHIFT:
;
;     LSHIFT  <"0FF">,< X,Y OR U >,< BYTE LENGTH >
;
; CHECK FOR PROPER NO. OF ARGUMENTS
;
;
; CHECK FOR PROPER POINTER REG.( X OR Y )
;
;
; CHECK NO. OF BYTES ARGUMENT; MUST BE > 0
; AND <= 10.
;
;
;
; START CODE GENERATION
;
        rol     (FRACT)+(3)-1,y
        rol     (FRACT)+(3)-2,y
        rol     (FRACT)+(3)-3,y
;
;
; LSHIFT FRACT,Y,3
;
;
;  THIS MACRO DOES A LEFT SHIFT ON A MULTI-
; PRECISION OPERAND THAT IS UP TO 10 BYTES
; LONG, WHOSE MOST SIG. BYTE IS POINTED TO
; BY EITHER 0FF,X , OFF,Y , OR OFF,U; WHERE
; "OFF" IS A CONSTANT OFFSET SPECIFIED UPON
; INVOCATION OF THE MACRO. THE CARRY IS SHIFTED
; IN FROM THE LEFT.
;
; TO INVOKE LSHIFT:
;
;     LSHIFT  <"0FF">,< X,Y OR U >,< BYTE LENGTH >
;
; CHECK FOR PROPER NO. OF ARGUMENTS
;
;
; CHECK FOR PROPER POINTER REG.( X OR Y )
;
;
; CHECK NO. OF BYTES ARGUMENT; MUST BE > 0
; AND <= 10.
;
;
;
; START CODE GENERATION
;
        rol     (FRACT)+(3)-1,y
        rol     (FRACT)+(3)-2,y
        rol     (FRACT)+(3)-3,y
;
;
;
;
; RETURN CCREG WITH C BIT SET
;
        lda     CCREG,u
        anda    #($FF-(N+V+Z))
        ora     #C
        sta     CCREG,u
;
;
        rts                      ; RETURN
;
;
;
;*************************************************************
;
; PROCEDURE FIXZER
;
;     HANDLES FIXES WHERE THE INPUT ARGUMENT IS ZERO
;
;  ON ENTRY: ARG2 CONTAINS THE INPUT ARGUMENT
;            U - STACK FRAME POINTER
;
;  ON EXIT: RESULT CONTAINS THE RESULT
;           U,S - UCHANGED
;           X,Y,D,CC - DESTROYED
;
FIXZER: equ     *
;
; SET Z BIT IN CCREG
;
        lda     CCREG,u
        anda    #($FF-(N+V+C))
        ora     #Z               ; SET Z BIT
        sta     CCREG,u
;
; RETURN A ZERO
;
        lbsr    RTZERO
;
        rts                      ; RETURN
;
;
;*****************************************************************
;
; PROCEDURE INTEGER
;
;    INTEGER TAKES THE FLOATING OPERAND RESIDING
; IN ARG2  AND RETURN THE INTEGER PART AS  IT'S
; RESULT
;
; ON ENTRY: ARG2 CONTAINS THE INPUT ARGUMENT
;           U - STACK FRAME POINTER
;
; ON EXIT: STACK FRAME RESULT CONTAINS THE INTEGER PART
;          U - UNCHANGED
;          X,Y,A,B,CC - DESTROYED
;
;
;
; LOCAL EQUATES
;
LOWBND: equ     -2
;
GETINT: equ     *
;
; FIRST MOVE THE ARGUMENT TO THE RESULT
;
        leax    ARG2,u           ; SOURCE
        leay    RESULT,u         ; DESTINATION
;
        lbsr    FPMOVE
;
; CHECK FOR AN UNNORMAL ZERO AND IF THIS IS THE
; CASE JUST RETURN THE ARGUMENT AS IS
;
        lbsr    TFRACT
; IFCC EQ  FRACTION IS ZERO
        bne     EI0233
        bra     EXINT            ; ESCAPE INTEGER ROUTINE
;
EI0233:                          ; ENDIF
;
; FIND PRECISION OF THE OPERAND
;
        ldb     RPREC,u          ; GET THE PRECISION INDEX
        pshs    b                ; SAVE PRECISION ON THE STACK
;
; IF THE EXPONENT IS LARGE ENOUGH SO THAT NO FRACTION
; PART EXITS THEN JUST RETURN THE INPUT ARGUMENT AS IS
;
        leax    >SIGSIZ,pcr      ; SIGNIFICAND LENGTH TABLE
        abx
        ldd     EXPR,u
        cmpd    0,x              ; IF D,LT,(0,X)  EXPONENT BELOW UPPER BOUND
        bge     EI0234
;
; IF THE EXPONENT IS BELOW THE LOWER BOUND THEN JUST
; OR ALL THE FRACTION BYTES INTO THE STIKY BYTE AND
; ZERO OUT THE FRACTION.
;
        cmpd    #LOWBND          ; IF D,LE,#LOWBND  EXPONENT BELOW LOWER BOUND
        bgt     EI0235
        clr     STIKY,u          ; INITIALIZE STIKY BYTE
        leax    RESULT,u
        lbsr    FILSKY           ; FILL STICKY
;
; NOW UPDATE EXPONENT WITH CORRECT VALUE
;
        ldb     0,s
        leax    >SIGSIZ,pcr
; MOVD (B,X),(EXPR,U)
        ldd     b,x
        std     EXPR,u
;
; MOVD (#00),(EXP2,U)
        ldd     #00
        std     EXP2,u
;
; ELSE IF THE EXPONENT WITHIN THE UPPER AND LOWER
; BOUNDS THEN RIGHT SHIFT THE SGNIFICAND WHILE
; INCREMENTING THE EXPONENT WHILE ADDITIONALLY
; ORING INTO THE STIKY BYTE THE BITS THAT FALL
; OFF THE END OF THE STACK FRAME ARGUMENT.
;
        bra     EI0236           ; ELSE EXPONENT  WITHIN BOUNDS
EI0235:
;
; NOW UPDATE EXPONENT WITH CORRECT VALUE
;
        leax    >SIGSIZ,pcr
        ldb     0,s              ; PRECISION INDEX
; MOVD (B,X),(EXPR,U)  MOVE EXPONENT
        ldd     b,x
        std     EXPR,u
;
        subd    EXP2,u           ; CALCULATES # OF SHIFTS TO DO
        clr     STIKY,u          ; INITIALIZE STIKY BYTE
        leax    RESULT,u
        lbsr    DENORM           ; DENORMALIZE RESULT
;
;
EI0236:                          ; ENDIF  EXPONENT BELOW LOWER BOUND
;
; ROUND THAT FRACTIONAL PART OF SIGNIFICAND LIES
; WITHIN ROUNDING PRECISION
;
        leax    RESULT,u
        lbsr    ROUND
;
; NOW NORMALIZE THE RESULT AGAIN
;
; IF THE ARGUMENT WAS ORIGINALLY NORMALIZED THEN
; THEN NORMALIZE AS USUAL
;
        lda     FRACT2,u         ; LOOK AT ORIGINAL ARGUMENT
; IFCC LT  ORIGINALLY NORMALIZED
        bge     EI0237
        lbsr    LNORM
;
; ELSE IF THE ARGUMENT WAS ORIGINALLY UNORMALIZED
; THEN ONLY SHIFT THE SIGNIFICAND UNTIL IT REFLECTS
; THE ORIGINAL PRECISION, I.E. EXPONENT SAME AS BEFORE
;
        bra     EI0238           ; ELSE ORIGINALLY  UNORMALIZED
EI0237:
        ldy     EXP2,u           ; USE ORIGINAL EXP. AS REFERENCE
        lbsr    ENORM
;
EI0238:                          ; ENDIF  ORIGINALLY NORMALIZED
;
EI0234:                          ; ENDIF  EXPONENT ABOVE UPPER BOUND
;
        leas    1,s              ; CLEAN UP STACK
;
EXINT:  equ     *
;
        rts                      ; RETURN
;
;
; SIGNIFICAND SIZE TABLE
;
SIGSIZ: fdb     23
        fdb     52
        fdb     63
        fdb     23
        fdb     52
;
; G-BYTE OFFSET TABLE
;
GOSET:  fcb     3                ; SINGLE
        fcb     6                ; DOUBLE
        fcb     8                ; EXTENDED
        fcb     3                ; SINGLE
        fcb     6                ; EXT. FORCE TO DOUBLE
;
;
;
;******************************************************************
;
;
;**************************************************************
;
; PROCEDURE FLOAT
;    FLOAT CONVERTS A BINARY INTEGER TO A FLOATING
; REPRESENTATION. THE INPUT ARGUMENT CAN EIHTER BE
; A 16 OR 32 BIT SIGNED INTEGER. IF THE ARGUMENT
; IS 32 BIT LONG AND THE DESTINATION IS SINGLE
; THEN THE VALUE IS ROUNDED ONCE.
;
;  ON ENTRY:
;     U IS A STACK FRAME POINTER
;
;  ON EXIT:
;     RESULT CONTAINS A FLOATING VALUE REPRESENTING
;     THE BINARY INTEGER.
;
FLOAT:  equ     *
;
        leax    RESULT,u
        ldb     #ARGSIZ-1
WH0239:
        cmpb    #00              ; WHILE B,GE,#00
        blt     EW0240
        clr     b,x
        decb
;
        bra     WH0239           ; ENDWH
EW0240:
;
; SET EXPONENT TO PROPER VALUE
;
        lda     FUNCT,u          ; CHECK FUNCTION
        cmpa    #FCFLTS          ; IF A,EQ,#FCFLTS  SINGLE PRECISION FLOAT
        bne     EI0241
        leay    SINTSZ,pcr
;
        bra     EI0242           ; ELSE
EI0241:
        leay    DINTSZ,pcr       ; DOUBLE PRECISION FLOAT
;
EI0242:                          ; ENDIF
;
; MOVE INTEGER TO RESULT
;
; MOVD (0,Y),(EXPR,U)
        ldd     0,y
        std     EXPR,u
;
; MOVD (FRACT2,U),(FRACTR,U)
        ldd     FRACT2,u
        std     FRACTR,u
; MOVD (FRACT2+2,U),(FRACTR+2,U)
        ldd     FRACT2+2,u
        std     FRACTR+2,u
;
; CHECK SIGN OF INTEGER AND NEGATE THE INTEGER
; IF NECESSARY.
;
        lda     FRACTR,u
; IFCC LT  SIGN NEGATIVE
        bge     EI0243
        lda     #$80             ; SET SIGN NEGATIVE
        sta     RESULT,u
;
        leax    FRACTR,u
        com     0,x
        com     1,x
        com     2,x
        neg     3,x
        bcs     OUTFLT
        inc     2,x
        bne     OUTFLT
        inc     1,x
        bne     OUTFLT
        inc     0,x
;
;
OUTFLT: equ     *
;
EI0243:                          ; ENDIF  INTEGER NEGATIVE
;
; NORMALIZE RESULT
;
        leax    RESULT,u
;
        lbsr    SNORM
;
; IF THE ARGUMENT WAS 32 BITS LONG AND THE PRECISION
; IS SINGLE, THEN ROUND THE RESULT TO YIELD EXACT
; REPRESENTATION
;
        lda     FUNCT,u
        cmpa    #FCFLTD          ; IF A,EQ,#FCFLTD  DOUBLE PRECISION FLOAT
        bne     EI0244
        lda     RPREC,u          ; PRECISION RESULT
        cmpa    #SIN             ; IF A,EQ,#SIN  SINGLE PRECISION
        bne     EI0245
        bra     RND
;
        bra     EI0246           ; ELSE
EI0245:
        cmpa    #EFS             ; IF A,EQ,#EFS  FORCE TO SINGLE:
        bne     EI0247
;
RND:    equ     *
;
        sta     STIKY,u          ; SET STIKY BYTE
;
        lbsr    ROUND            ; ROUND RESULT
;
EI0247:                          ; ENDIF
EI0246:                          ; ENDIF  SINGLE PRECISION
;
EI0244:                          ; ENDIF  DOUBLE PRECISION FLOAT
;
;
        rts                      ; RETURN
;
;


;;; COMP.SA
;
; LINKING LOADER DEFINITIONS
;
;
;
; REVISION HISTORY:
;   DATE        PROGRAMMER     REASON
;
;  28.MAY.80    G. STEVENS     ORIGINAL
;  30.MAY.80    G. STEVENS     REWRITE CLRES
;  06.JUN.80    G. STEVENS     REWORK CLRES & CLEAN UP DOC.
;  01.JUL.89    G. STEVENS     REMOVE DUPLICATE TABLES
;  17.JUL.80    G. STEVENS     ADD NAN__ PROCEDURES
;  29.JUL.80    G. WALKER      'CLRES' CLEARS ENTIRE FRACTION
;  04.AUG.80    G. STEVENS     'CLRES' HANDLES DOUBLE CORRECTLY
;  07.AUG.80    G. STEVENS     REMOVE NAN3 AND REPLACE LBSR'S
;  14.AUG.80    G. STEVENS     ADD UNDEFLOW ADJUST TO COMP
;  14.AUG.80    G. STEVENS     ADD ISDNRM FUNCTION
;  14.AUG.80    G. STEVENS     CHANGE PARAMETERS OF ISDNRM
;  27.AUG.80    J. BONEY       ADD IOPSET
;
;
;****************************************************************
;
; NOW HERE ARE SOME REGULARLY USED CONSTANTS
;
; INFINITY
;
INFIN:  fcb     00,$7F,$FF,00,00,00
        fcb     00,00,00,00,00,00
        fcb     TYINF
;
; ZERO
;
ZERO:   fcb     00,$80,00,00,00,00
        fcb     00,00,00,00,00,00
        fcb     TYINF
;
; NOT A NUMBER( NAN )
;
NANVAL: fcb     00,$7F,$FF,00,00,00
        fcb     00,00,00,00,00,00
        fcb     TYNAN
;
; LARGE NUMBER
;
LARGE:  fcb     00,00,00,$FF,$FF,$FF
        fcb     $FF,$FF,$FF,$FF,$FF,$FF
        fcb     00
;
; TABLE OF DENORMALIZED EXPONENTS
;
DNMTBL: fdb     SMINEX+1
        fdb     DMINEX+1
        fdb     EMINEX
        fdb     EMINEX
        fdb     EMINEX
;
;
;
;*****************************************************************
;
; SUBROUTINE  RTNAN
;
;   THIS ROUTINE BUILDS A "NAN". THAT IS
; IT COPIES A "NAN" CONSTANT INTO THE
; RESULT ADN THEN GRABS THE "NAN" ADDRESS
; AND PUTS THIS INTO THE RESULT. THE CALLER
; PC CONTAINED IN THE STACVK FRAME IS
; CONSIDERED THE "NAN" ADDRESS.
;
; ON ENTRY: U - STACK FRAME POINTER
;
; ON EXIT: STACK FRAME RESULT CONTAINS A NAN
;          CC DESTROYED
;
;
RTNAN:  equ     *
;
; SET UP THE MOVE
;
        pshs    x,y,d            ; SAVE CALLER'S REGS
        leax    NANVAL,pcr       ; POINT X TO NAN CONST.
        leay    RESULT,u         ; POINT Y TO RESULT
;
; MOVE NAN CONSTANT TO RESULT
;
        lbsr    FPMOVE
;
; GET PC FROM STACK FRAME
;
        ldd     CALLPC,u
;
; PUT ADDRESS INTO THE 16 BITS JUST
; TO THE RIGHT OF THE T-BIT
;
        leax    FRACTR,u         ; POINT X TO FRACTION
;
; LEAST SIG. TWO BITS INTO BYTE 3 OF
; FRACTION
;
; SRD 1
; N IS OKAY; DO THE SHIFTS
        lsra
        rorb
        ror     2,x
; SRD 1
; N IS OKAY; DO THE SHIFTS
        lsra
        rorb
        ror     2,x
;
; MOST SIG. 14 BITS OF ADDRESS RIGHT
; JUSTIFIED INTO BYTES 1&2 OF FRACTION.
;
        std     0,x
;
        puls    x,y,d,pc         ; RESTORE AND RETURN
;
; HERE ARE THE INVALID OPERATION HANDLERS. THEY NEED TO
; BE DEFINED WITH UNIQUE ENTRY POINTS FOR THESE CASES
; SINCE THESE ROUTINES ARE ENTRIES IN THE DISPATCH
; TABLES.
;
; PROCEDURES NAN__
;
;      SIGNALS INVALID OPERATION OF THE TYPE SPECIFIED
; BY THE NUMERAL IN THE PROCEDURE NAME AND RETURNS
; A NAN.
;
NAN1:   equ     *
;
        lda     #01
        bsr     IOPSUB           ; SIGNAL INVALID OPERATION
        rts
;
;
NAN4:   equ     *
;
        lda     #04
        bsr     IOPSUB           ; SIGNAL INVALID OPERATION
        rts
;
;
NAN9:   equ     *
;
        lda     #09
        bsr     IOPSUB           ; SIGNAL INVALID OPERATION
        rts
;
;
NAN10:  equ     *
;
        lda     #10
        bsr     IOPSUB           ; SIGNAL INVALID OPERATION
        rts
;
;
; PROCEDURE IOPSUB
;
;     IOPSUB IS THE PROCEDURE INVOKED BY THE IOP MACRO
; TO DO THE WORK OF SETTING THE IOP CODE IN THE SECONDARY
; STATUS BYTE AND THE INVALID OPERATION BIT IN THE
; PRIMARY STATUS BYTE. ADDITIONALLY SINCE A NAN IS RETURNED
; EVERY TIME IOP IS INVOKED THE CALL IS PLACED HERE.
;
; ON ENTRY: A - REG. CONTAINS THE IOP CODE
;
; ON EXIT: SECONDARY STATUS CONTAINS THE IOP CODE &
;          MAIN STATUS HAS ITS IOP BIT SET AND THE
;          STACK FRAME RESULT CONTAINS A NAN.
;
; PROCEDURE IOPSET
;
; IOPSET DOES THE SAME THING AS IOPSUB EXCEPT IT
; DOES NOT RETURN A NAN.
;
;
IOPSUB: equ     *
        bsr     RTNAN            ; RETURN A NAN
;
IOPSET: equ     *
        sta     TSTAT+1,u        ; SET INVALID OPERATION CODE
        lda     TSTAT,u          ; SET IOP BIT IN MAIN STATUS
        ora     #ERRIOP
        sta     TSTAT,u
;
;
        rts                      ; RETURN
;
;
;**************************************************************
;
; PROCEDURE CLRES
;
;    CLRES ZEROS OUT THE BYTES BEYOND THE PRECISION
; OF A F. P. NUMBER SO THAT FALSE SIGNIFICANCE
; WILL NOT BE INTRODUCED UPON NORMALIZATION.
;
;  ON ENTRY:
;           X POINTS TO THE F.P. VALUE
;           B CONTAINS THE PRECISION INDEX
;  ON EXIT: F.P. VALUE HAS ALL ZEROES BEYOND IT'S
;           PRECISION.
;
;
CLRES:  equ     *
;
        pshs    x,d              ; SAVE CALLERS REGS
        leay    >CLTBL,pcr
        lsrb                     ; HALVE PREC. OFFSET
        lda     b,y              ; GET OFFSET
;
; IF THE PRECISION IS DOUBLE FIX UP THE
; UNUSUAL BYTE
;
        lslb                     ; RESTORE OFFSET
        cmpb    #DBL             ; IF B,EQ,#DBL  DOUBLE PRECISION
        bne     EI0248
        bra     MASKOF
;
EI0248:                          ; ENDIF
;
        cmpb    #EFD             ; IF B,EQ,#EFD  EXTENDED W/ FORCE TO DOUBLE
        bne     EI0249
;
MASKOF: equ     *
;
        ldb     a,x
        andb    #BIT7+BIT6+BIT5+BIT4+BIT3
        stb     a,x
        inca
;
EI0249:                          ; ENDIF
;
; ZERO THE NECESSARY # OF BYTES
;
WH0250:
        cmpa    #(ARGSIZ-1)      ; WHILE A,LT,#(ARGSIZ-1)
        bge     EW0251
        clr     a,x
        inca
        bra     WH0250           ; ENDWH
EW0251:
;
;
        puls    x,d,pc           ; RESTORE AND RETURN
;
; TABLE OF BYTE BOUNDARY OFFSETS
;
CLTBL:  fcb     06               ; SINGLE
        fcb     09               ; DOUBLE
        fcb     11               ; EXTENDED
        fcb     06               ; EXTND (ROUND SING.)
        fcb     09               ; EXTND (ROUND DBL.)
        fcb     03               ; CLEAR ENTIRE FRACTION (INDEXED BY 'CLRFRC')
        fcb     00               ; CLEAR ENTIRE STACK FRAME ARGUMENT
;
;
;
;
;
;
;
;
;******************************************************************
;
;  SUBROUTINE  RTAR1
;
; THIS ROUTINE MOVES A 13 BYTE
; BLOCK OF CODE FROM LOCATION#
; ARG1 TO LOCATION RESULT. ALL
; ADDRESSING IS DONE RELATIVE TO
; STACK POINTER, U .
;
; ON ENTRY: U - STACK FRAME POINTER
;
; ON EXIT: STACK FRAME RESULT CONTAINS THE
;          FLOATING VALUE RESIDING IN ARG1.
;          X,Y,B,CC - DESTROYED
;
;
;
; SET UP THE MOVE
;
RTAR1:  leax    ARG1,u           ; POIT TO ARG1
        leay    RESULT,u         ; POINT Y TO RESULT
;
; MOVE ARG1 TO RESULT ( 13 BYTES )
;
        lbsr    FPMOVE
;
        bsr     ADJUST_COMP      ; ADJUST POSSIBLE APPARENT UNDERFLOW
;
        rts                      ; RETURN
;
;******************************************************************
;
; SUBROUTINE RTAR2
;
;
; THIS ROUTINE MOVES A 23 BYTE
; BLOCK OF CODE FROM LOCATION#
; ARG2 TO LOCATION RESULT. ALL
; ADDRESSING IS DONE RELATIVE TO
; STACK POINTER, U .
;
; ON ENTRY: U - STACK FRAME POINTER
;
; ON EXIT: STACK FRAME RESULT CONTAINS THE FLOATING
;          VALUE RESIDING IN ARG2.
;          X,Y,B,CC - DESTROYED
;
RTAR2:  equ     *
;
; SET UP THE MOVE
;
        leax    ARG2,u           ; POINT X TO ARG2
        leay    RESULT,u         ; POINT Y TO RESULT
;
; MOVE ARG2 TO RESULT ( 13 BYTES )
;
        lbsr    FPMOVE
;
        bsr     ADJUST_COMP      ; ADJUST POSSIBLE APPARENT UNDERFLOW
;
        rts                      ; RETURN
;
;****************************************************************
;
; PROCEDURE  ADJUST
;
;    CHECKS AND ADJUSTS FOR AN APPARENT UNDEFLOW CONDITION
; THAT CAN ARRISE WHEN DENORMALIZED VALUES ARE NORMALIZED
; UPON ENTRY TO THE PACKAGE AND THEN JUST RETURNED TO THE
; USER THROUGH ONE OF THE COMPONENT ROUTINES. ADDITIONALLY
; IF THE VALUE IN QUESTION IS AN TRUE DENORMALIZED NUMBER
; THEN THE EXPONENT IS ADJUSTED BY ONE IN THE CASE OF SINGLE
; AND DOUBLE.
;
; ON ENTRY: FP. VALUE IS IN THE RESULT
;           U - STACK FRAME POINTER
;
; ON EXIT: FP. VALUE IS ADJUSTED IF NECCESSARY
;          U,S - UNCHANGED
;          X,Y,D,CC - DESTROYED
;
ADJUST_COMP: equ *
;
        lbsr    CHKUNF           ; CHECK FOR UNDERFLOW
;
; IFCC EQ  UNDERFLOW CONDITION EXISTS
        bne     EI0252
        lbsr    UNFLNT           ; DENORMALIZE RESULT
;
        lda     TSTAT,u
        anda    #$FF-ERRUNF      ; CLEAR UNDERFLOW FLAG
        sta     TSTAT,u
;
        bra     EI0253           ; ELSE
EI0252:
        leax    RESULT,u
        lda     RPREC,u          ; GET PRECISION
        bsr     ISDNRM
; IFCC EQ  VALUE IS DENORMALIZED
        bne     EI0254
        cmpa    #DBL             ; IF A,LE,#DBL  SINGLE OR DOUBLE
        bgt     EI0255
        ldd     EXPR,u
        subd    #01              ; ADJUST EXPONENT
        std     EXPR,u
;
EI0255:                          ; ENDIF
EI0254:                          ; ENDIF
EI0253:                          ; ENDIF
;
;
        rts                      ; RETURN
;
;
;*****************************************************************
;
;  FUNCTION  ISDNRM
;
;     CHECKS TO SEE IF A FLOATING VALUE DENORMALIZED
; OR NOT.
;
; ON ENTRY: X - POINTS AT THE STACK FRAME ARGUMENT
;           A - CONTAINS THE PRECISION INDEX
;           U - STACK FRAME POINTER
;
; ON EXIT: Z BIT SET IF DENORMALIZED IS TRUE
;          Z BIT CLEARED IF DENORMALIZED IS FALSE
;          D,X,Y - UNCHANGED
;
ISDNRM: equ     *
;
        pshs    d,x,y            ; SAVE CALLERS REGS.
;
        ldb     FRACT,x          ; CHECK FOR UNORMALIZED FRACTION
; IFCC GE  FRACTION IS UNORMALIZED
        blt     EI0256
        leay    DNMTBL,pcr       ; DENORMALIZED EXPONENT TABLE
        ldd     a,y
        cmpd    EXP,x            ; IF D,EQ,(EXP,X)  IF EXPONENT CHECKS
        bne     EI0257
        orcc    #Z
;
        bra     EI0258           ; ELSE
EI0257:
        andcc   #NZ              ; NOT DENORMALIZED
;
EI0258:                          ; ENDIF
EI0256:                          ; ENDIF
;
;
        puls    d,x,y,pc         ; RESTORE AND RETURN
;
;
;******************************************************************
;
;  SUBROUTINE  RTDNAN
;
;
;    THIS ROUTINE MOVES ARG2, IN "NAN" FORM
; TO THE RESULT WITH THE D BIT SET TO SIGNIFY
; THAT THE "NAN" HAS MET ANOTHER "NAN" WHILE
; PERFORMING SOME OPERATION.
;
; ON ENTRY: ARG2 CONTAINS A NAN
;           U - STACK FRAME POINTER
;
; ON EXIT: RESULT CONTAINS THE NAN RESIDING IN ARG2
;          WITH THE D BIT SET.
;          X,Y,A,CC - DESTROYED
;          U - UNCHANGED
;
; LOCAL EQUATE
;
DSET:   equ     $80
;
; MOVE ARG2 (NAN) TO THE RESULT
;
RTDNAN: bsr     RTAR2
;
; SET D BIT
;
        lda     #DSET            ; GET DSET MASK
        sta     RESULT,u         ; OR THE MASK IN
;
        rts                      ; RETURN
;
;
;******************************************************************
;
;  SUBROUTINE RTZERO
;
;
;   THIS ROUTINE MOVES THE VALUE ZERO TO
; THE RESULT WITH THE SIGN OF RESULT SET
; TO THE EXCLUSIVE-OR OF THE SIGNS OF ARG1
; AND ARG2. ALL ADRESSING IS DONE RELATIVE
; TO STACK POINTER, U .
;
RTZERO: leax    ZERO,pcr         ; POINT TO CONSTANT ZERO
;
; MOVE THE CONSTANT ZERO TO RESULT WITH
; THE SIGN OF THE RESULT BEING SET TO THE
; EXCLUSIVE-OR OF THE SIGNS OF ARG1 AND ARG2.
;
        bsr     MOVXOR
;
        rts                      ; RETURN
;
;**************************************************************
;
;  SUBROUTINE  RTINF
;
;
;    THIS ROUTINE MOVES THE VALUE INFINITY
; TO THE RESULT WITH THE SIGN OF THE RESULT
; SET TO THE EXCLUSIVE-OR OF THE SIGNS OF
; ARG1 AND ARG2. ALL ADDRESSING IS DONE
; RELATIVE TO THE STACK POINTER, U .
;
; ON ENTRY: U - STACK FRAME POINTER
;
; ON EXIT: STACK FRAME RESULT CONTAINS ZERO WITH THE
;          SIGN SET TO THE X-OR OF SIGN OF ARG1 & ARG2.
;          X,Y,CC,A - DESTROYED
;          U - UNCHANGED
;
RTINF:  equ     *
;
        leax    INFIN,pcr        ; POINT TO CONSTANT INFINITY
;
; MOVE THE CONSTANT INFINITY TO THE RESULT WITH
; THE SIGN SET TO THE EXCLUSIVE-OR OF THE SIGNS
; OF ARG1 AND ARG2.
;
        bsr     MOVXOR
;
        rts                      ; RETURN
;
;
;*****************************************************************
;
;  SUBROUTINE  RTNAR2
;
;   THIS ROUTINE MOVES THE NEGATIVE OF
; ARG2 TO RESULT. ALL ADDRESSING IS DONE
; RELATIVE TO STACK POINTER, U .
;
; ON ENTRY: U - STACK FRAME POINTER
;
; ON EXIT: STACK FRAME CONTAINS THE NEGATIVE OF THE
;          FLOATING VALUE RESIDING IN ARG2.
;          X,Y,CC,A - DESTROYED
;          U - UNCHANGED
;
RTNAR2: equ     *
;
        bsr     RTAR2            ; MOVE ARG2 TO THE RESULT
;
        lda     SIGNR,u
        eora    #$80             ; COMPLEMENT SIGN OF RESULT
        sta     SIGNR,u
;
        rts                      ; RETURN
;
;******************************************************************
;
;  SUBROUTINE  MOVXOR
;
;   THIS ROUTINE MOVES A BLOCK OF DATA , WHOSE
; LOCATION IS POINTED TO BY THE X-REG. TO THE
; RESULT AND REPLACES THE SIGN OF THE RESULT
; WITH THE EXCLUSIVE-OR OF THE SIGNS OF ARG1
; AND ARG2.
;
MOVXOR: equ     *
;
        leay    RESULT,u
;
; MOVE THE VALUE
;
        lbsr    FPMOVE
;
; PERFORM X-OR OF THE SIGNS OF ARG1 & ARG2
;
        lda     SIGN1,u          ; GET SIGN OF ARG1
        eora    SIGN2,u          ; X-0R WITH SIGN ARG2
        sta     SIGNR,u          ; STORE AT RESULT
;
        rts                      ; RETURN
;
;
;*******************************************************************
;
;  SUBROUTINE  MOVE
;
;
;   THIS ROUTINE MOVES A BLOCK OF DATA,WHOSE
; LOCATION IS POINTED TO BY THE X-REG., TO
; A LOCATION POINTED TO BY THE Y-REG.. THE
; NO. OF BYTES TO BE MOVED IS CONTAINED IN
; REG. B.
;
; ON ENTRY:
;          X-REG. POINTS TO THE START OF THE
;         BLOCK TO BE MOVED.
;
;          Y-REG. POINTS TO THE START OF THE
;         DESTINATION TO WHICH THE BLOCK IS BEING
;         MOVED.
;
;          B-REG. CONTAINS THE NO. OF BYTES TO BE
;         MOVED.
;
;
MOVE:   lda     ,x+              ; LOAD FROM SOURCE
        sta     ,y+              ; STORE AT DESTINATION
        decb                     ; CHECK BYTE COUNT
        bgt     MOVE             ; BRANCH TILL DONE
;
        rts                      ; RETURN
;
;


;;; COMPARE.SA
;
; LINKING LOADER DEFINITIONS
;
;
;
; REVISION HISTORY:
;   DATE        PROGRAMMER     REASON
;
;  23.MAY.80    G. STEVENS     ORIGINAL
;  01.JUL.80    G. STEVENS     FIX CMP. STEP2 SO THAT IT
;                              DOESN'T BOMB THE CCR.
;  07.JUL.80    G. STEVENS     ADD ROUTINES FOR UNNORMALIZED
;  14.AUG.80    G. STEVENS     CHANGE CONDITIONS FOR ERRUN
;  19.AUG.80    G. STEVENS     ADD CODE TO HANDLE UNORMAL ZEROS
;  22.AUG.80    G. STEVENS     PREDICATE CMP'S SET UNORDERED PROPERLY     RDERED PROPER
;
;
;
; HERE IS THE FUNCTION COMPARE AND ITS
; SUPPORT ROUTINES. AS WITH MOST OF THE
; OTHER FUNCTIONS, COMPARE MAKES USE OF
; A TABLE TO CALL ONE OF SEVERAL PROCEDURES
; DEPENDING ON THE TYPE OF THE INPUT OPERANDS.
; EACH OF THESE SUB PROCEDURES PERFORMS THE
; OPERATION AND THEN CALLS A GENERAL
; PROCEDURE TO DO THE FINAL ACTION OF
; EITHER RETURNING CONDITION CODES SET
; TO THE RESULT OF THE COMPARE OR
; AFFIRMING/DISAFFIRMING A SET OF INPUT
; PREDICATES.
;
;
; LOCAL EQUATES
;
; PREDICATE BIT EQUATES
;
UN:     equ     BIT0
LT:     equ     BIT1
EQ:     equ     BIT2
GT:     equ     BIT3
NE:     equ     BIT4
GE:     equ     BIT3+BIT2
LE:     equ     BIT1+BIT2
;
;
; CONDITION CODE EQUATES
;
CCGT:   equ     00
CCLT:   equ     N
CCEQ:   equ     Z
CCUN:   equ     C
;
NCCGT:  equ     N+Z+V+C
NCCLT:  equ     Z+V+C
NCCEQ:  equ     N+V+C
NCCUN:  equ     N+Z+V
;
;******************************************************************
;
; PROCEDURE A:
;
; NON SPECIAL CASE COMPARE
;
; PROCEDURE MAGCMP
;
;   MAGCMP DOES THE NON-SPECIAL CASE COMPARES
; IT FIST LOOKS AT THE SIGNS OF THE OPERANDS
; TO SEE IF THEY TELL THE STORY, AND THEN, IF
; NECESSARY COMPARES THE MAGNITUDES OF ARG1
; ARG2.
;
; CHECK THE SIGNS OF THE ARGUMENTS
;
MAGCMP: lda     ARG1,u           ; SIGN ARG1
        eora    ARG2,u           ; SIGN ARG2
; IFCC LT  SIGNS NOT THE SAME
        bge     EI0259
        lda     ARG1,u
; IFCC LT  ARG1 NEGATIVE
        bge     EI0260
        ldb     #BIT1            ; SET  <
;
        bra     EI0261           ; ELSE
EI0260:
        ldb     #BIT3            ; SET  >
;
EI0261:                          ; ENDIF
;
; ELSE IF THE SIGNS ARE THE SAME WILL
; HAVE TO DO A MAGNITUDE ON ARG1 AND ARG2
;
        lbra    EI0262           ; ELSE L  SIGN ARE SAME
EI0259:
        ldd     EXP1,u
        cmpd    EXP2,u           ; COMPARE EXPONENTS
; IFCC NE  EXPONENTS UNEQUAL
        beq     EI0263
        pshs    cc               ; SAVE CC REG.
        lda     ARG1,u           ; CHECK SIGN
;
; IF THE SIGN OF THE ARGUMENTS IS POSITIVE
; THEN ASSIGN PREDICATES AS THE CONDITION
; CODES INDICATE.
;
; IFCC GE  SIGN BOTH POSITIVE
        blt     EI0264
        puls    cc               ; GET ORIGINAL CC INFO
; IFCC GT
        ble     EI0265
        ldb     #BIT3            ; SET  >
;
        bra     EI0266           ; ELSE
EI0265:
        ldb     #BIT1            ; SET  <
;
EI0266:                          ; ENDIF
;
; ELSE IF SIGNS ORIGINALLY BOTH NEGATIVE
; THEN CODITION CODES ARE OPPOSITE.
;
        bra     EI0267           ; ELSE SIGNS  BOTH NEGATIVE
EI0264:
        puls    cc               ; GET OSIGINAL CC INFO
; IFCC GT
        ble     EI0268
        ldb     #BIT1            ; SET  <
;
        bra     EI0269           ; ELSE
EI0268:
        ldb     #BIT3            ; SET  >
;
EI0269:                          ; ENDIF
;
EI0267:                          ; ENDIF  SIGNS POSITIVE
;
        bra     EI0270           ; ELSE EXPONENTS  EQUAL
EI0263:
;
; SET UP THE COMPARE
;
        leax    FRACT1,u
        leay    FRACT2,u
        clrb
        lda     b,x              ; INITIALIZE A REG.
;
; COMPARE MAGNITUDES
;
WH0271:
        cmpa    b,y              ; WHILE A,EQ,(B,Y)
        bne     EW0272
        cmpb    #(ARGSIZ-4)      ; IF B,GE,#(ARGSIZ-4)
        blt     EI0273
        bra     AREQU
EI0273:                          ; ENDIF
        incb
        lda     b,x
        bra     WH0271           ; ENDWH
EW0272:
;
;
AREQU:  equ     *
;
        pshs    cc               ; SAVE CC REG.
;
; BASED ON THE CONDITION CODES AND SIGN
; OF THE ARGUMENTS, GET PREDICATE BITS.
;
; IF B CONTAINS ( ARGSIZ-4 ) THE N THE
; ARE EQUAL.
;
        cmpb    #(ARGSIZ-4)      ; IF B,GE,#(ARGSIZ-4)
        blt     EI0274
        ldb     #BIT2            ; SET =
        leas    1,s              ; RESTORE STACK
;
        bra     EI0275           ; ELSE
EI0274:
        lda     ARG1,u           ; CHECK SIGN
;
; IF THE SIGN OF THE ARGUMENTS IS POSITIVE
; THEN ASSIGN PREDICATES AS THE CONDITION
; CODES INDICATE.
;
; IFCC GE  SIGN BOTH POSITIVE
        blt     EI0276
        puls    cc               ; GET ORIGINAL CC INFO
; IFCC CC  ARG1 >  ARG2
        bcs     EI0277
        ldb     #BIT3            ; SET  >
;
        bra     EI0278           ; ELSE
EI0277:
        ldb     #BIT1            ; SET  <
;
EI0278:                          ; ENDIF
;
; ELSE IF SIGNS ORIGINALLY BOTH NEGATIVE
; THEN CODITION CODES ARE OPPOSITE.
;
        bra     EI0279           ; ELSE SIGNS  BOTH NEGATIVE
EI0276:
        puls    cc               ; GET OSIGINAL CC INFO
; IFCC CC  ARG1 < ARG2
        bcs     EI0280
        ldb     #BIT1            ; SET  <
;
        bra     EI0281           ; ELSE
EI0280:
        ldb     #BIT3            ; SET  >
;
EI0281:                          ; ENDIF
;
EI0279:                          ; ENDIF  SIGNS POSITIVE
;
EI0275:                          ; ENDIF  SIGNIFICANDS EQUAL
;
EI0270:                          ; ENDIF  EXPONENTS EQUAL
;
EI0262:                          ; ENDIF  SIGNS NOT THE SAME
;
; PROCEED TO STEP II TO EITHER SET CCR
; OR AFFIRM/DISAFFIRM A PREDICATE.
;
        lbsr    CMPST2
;
;
;
        rts                      ; RETURN
;
;
;
;
;*****************************************************************
;
; PROCEDURE B:
;
; INFINITY AS ARG2 AND ARG1 <> NAN OR INFINITY
;
;
; PROCEDURE  INFAR2
;
;   INFAR2 HANDLES THE CASE WHRER ARG2 IS
; INFINITY AND ARG1 IS NOT EITHER A NAN OR
; INFINITY.
;
; CHECK CLOSURE MODE
;
INFAR2: lda     [PFPCB,u]
        lsra                     ; CLOSURE MODE BIT
; IFCC CS  AFFINE MODE
        bcc     EI0282
        lda     ARG2,u
;
; IF AFFINE MODE AND ARG2 = PLUS INFINITY
; THEN SIGNAL ARG1 > ARG2.
;
; IFCC GE  ARG2 = PLUS INFINITY
        blt     EI0283
        ldb     #BIT1            ; SET  <
;
; ELSE IF AFFINE MODE AND ARG2 = MINUS
; INFINITY THEN SIGNAL ARG1 > ARG2.
;
        bra     EI0284           ; ELSE
EI0283:
        ldb     #BIT3            ; SET  >
;
EI0284:                          ; ENDIF
;
; ELSE IF IN PROJECTIVE MODE THEN SIGNAL
; UNORDERED.
;
        bra     EI0285           ; ELSE PROJECTIVE
EI0282:
        ldb     #BIT0
;
EI0285:                          ; ENDIF
;
; PROCEED TO STEP II TO EITHER SET CCR
; OR AFFIRM/DISAFFIRM A PREDICATE.
;
        lbsr    CMPST2
;
        rts                      ; RETURN
;
;
;
;
;******************************************************************
;
; PROCEDURE  C:
;
; INFINITY AS ARG1 AND ARG2 <> NAN OR INFINITY
;
;
; PROCEDURE  INFAR1
;
;    INFAR1 HANDLES THE CASE OF COMPARE WHERE
; ARG1 IS INFINITY AND ARG2 IS NOT EITHER A
; NAN OR INFINITY.
;
; CHECK CLOSURE MODE
;
INFAR1: lda     [PFPCB,u]
        lsra
; IFCC CS  AFFINE MODE
        bcc     EI0286
        lda     ARG1,u
;
; IF IN AFFINE MODE AND ARG1 = PLUS INFINITY
; THEN SIGNAL ARG1 > ARG2.
;
; IFCC GE
        blt     EI0287
        ldb     #BIT3            ; SET  >
;
; ELSE IF IN AFFINE MODE AND ARG1 = MINUS
; INFINITY THEN SIGNAL ARG1 > ARG2.
;
        bra     EI0288           ; ELSE
EI0287:
        ldb     #BIT1            ; SET  <
;
EI0288:                          ; ENDIF
;
; ELSE IF IN PROJECTIVE MODE THEN SIGNAL UNORDERED
;
        bra     EI0289           ; ELSE PROJECTIVE  MODE
EI0286:
        ldb     #BIT0
;
EI0289:                          ; ENDIF
;
; PROCEED TO STEP II TO EITHER SET CCR OR
; AFFIRM/DISAFFIRM A PREDICATE.
;
        bsr     CMPST2
;
;
        rts                      ; RETURN
;
;
;
;
;******************************************************************
;
; PROCEDURE E:
;
; ARG1 AND ARG2 ARE BOTH INFINITY
;
;
; PROCEDURE  CMPINF
;
;    CMPINF HANDLES THE CASE OF COMPARE WHERE
; BOTH ARG1 AND ARG2 ARE INFINITY.
;
; CHECK CLOSURE MODE
;
CMPINF: lda     [PFPCB,u]
        lsra                     ; CLOSURE MODE BIT
;
; IF IN PROJECTIVE MODE THEN SIGNAL ARG1 = ARG2
;
; IFCC CC  PROJECTIVE MODE
        bcs     EI0290
        ldb     #BIT2            ; SET  =
;
; ELSE IN PROJECTIVE AND THE SIGNS OF THE
; ARGUMENTS ARE THE SAME THEN SIGNAL ARG1 = ARG2
;
        bra     EI0291           ; ELSE AFFINE  MODE
EI0290:
        lda     ARG1,u
        eora    ARG2,u
; IFCC GE  SIGNS EQUAL
        blt     EI0292
        ldb     #BIT2            ; SET  =
;
; ELSE IF SIGNS NOT THE SAME SET PREDICATE BITS
; ACCORDINGLY.
;
        bra     EI0293           ; ELSE
EI0292:
        lda     ARG1,u
; IFCC LT  SIGN ARG1 IS NEG.
        bge     EI0294
        ldb     #BIT1            ; SET  <
;
        bra     EI0295           ; ELSE SIGN  ARG1 IS POS.
EI0294:
        ldb     #BIT3
;
EI0295:                          ; ENDIF
;
EI0293:                          ; ENDIF  SIGNS EQUAL
;
EI0291:                          ; ENDIF  PROJECTIVE MODE
;
; PROCEED YO STEP II TO EITHER SET CC REG.
; OR AFFIRM/DISAFFIRM A PREDICATE.
;
        bsr     CMPST2
;
;
        rts                      ; RETURN
;
;
;
;
;******************************************************************
;
; PROCEDURE F:
;
; EITHER ARG1 OR ARG2 IS A NAN
;
;
; PROCEDURE NANCMP
;
;   NANCMP HANDLES A CMP WHERE EITHER ARG1 AND
; ARG2 IS A NAN.
;
NANCMP: ldb     #BIT0            ; SET UNORDERED
;
; PROCEED TO STEP II TO EITHER SET CC REG. OR
; AFFIRM/DISAFFIRM A PREDICATE.
;
        bsr     CMPST2
;
;
        rts                      ; RETURN
;
;
;
;
;***************************************************************
;
; PROCEDURE  G:
;
; BOTH ARG1 AND ARG2 ARE ZERO
;
;
; PROCEDURE CMPZER
;
;    CMPZER HANDLES THE CASE OF COMPARE WHERE
; BOTH ARG1 AND ARG2 ARE ZERO.
;
CMPZER: ldb     #BIT2            ; SET =
;
; PROCEED TO STEP II TO EITHER SET CC REG.
; SO AFFIRM/DISAFFIRM A PREDICATE.
;
        bsr     CMPST2
;
        rts                      ; RETURN
;
;
;
;
;***************************************************************
;
; PROCEDURE H:
;
;  ARG1 UNORMALIZED & ARG2 NORMALIZED
;
; PROCCEDURE  ARG1UN
;
;    ARGIUN HANDLES THE CASE OF COMPARE WHERE ARG1 IS
; UNORMALIZED. ARG1 IS NORMALIZED AS FAR AS THE LOWER BOUND ON THE
; EXPONENT ALLOWS.
;
;  ON ENTRY: U - STACK FRAME POINTER
;
;  ON EXIT:
;  IN PREDICATE COMPARES:
;       LOCATION CCREG ON THE STACCK FRAME CONTAINS THE
;  CONDITION ODES AS SET BY THE COMPARE.
;
;  IN PREDICATE COMPARES:
;       THE FIRST BYTE OF THE RESULTS FRACTION CONTAINS
;  TRUE($00) OR FALSE($FF) DEPENDING ON WHETHER THE
; PREDICATE WAS AFFIRMED OR DISAFFIRMED.
;
;       U - UNCHANGED
;       X,Y,D,CC - DESTROYED
;
ARG1UN: equ     *
;
; CHOOSE ARG1
;
        leax    ARG1,u
;
; NORMALIZE OPERAND AND PERFORM THE COMPARE AS WITH TWO NORMALIZED
; OPERANDS
;
        bsr     NRMCMP
;
;
        rts                      ; RETURN
;
;
;***************************************************************
;
; PROCEDURE I:
;
;  ARG2 UNORMALIZED & ARG1 NORMALIZED
;
; PROCCEDURE  ARG2UN
;
;    ARGIUN HANDLES THE CASE OF COMPARE WHERE ARG1 IS
; UNORMALIZED. ARG1 IS NORMALIZED AS FAR AS THE LOWER BOUND ON THE
; EXPONENT ALLOWS.
;
;  ON ENTRY: U - STACK FRAME POINTER
;
;  ON EXIT:
;  IN PREDICATE COMPARES:
;       LOCATION CCREG ON THE STACCK FRAME CONTAINS THE
;  CONDITION ODES AS SET BY THE COMPARE.
;
;  IN PREDICATE COMPARES:
;       THE FIRST BYTE OF THE RESULTS FRACTION CONTAINS
;  TRUE($00) OR FALSE($FF) DEPENDING ON WHETHER THE
; PREDICATE WAS AFFIRMED OR DISAFFIRMED.
;
;       U - UNCHANGED
;       X,Y,D,CC - DESTROYED
;
ARG2UN: equ     *
;
; CHOOSE ARG2
;
        leax    ARG2,u
;
; NORMALIZE OPERAND AND PERFORM THE COMPARE AS WITH TWO NORMALIZED
; OPERANDS
;
        bsr     NRMCMP
;
;
        rts                      ; RETURN
;
;***************************************************************
;
; PROCEDURE J:
;
;  ARG2 UNNORMALIZED & ARG1 UNNORMALIZED
;
; PROCCEDURE  BOTHUN
;
;     BOTHUN HANDLES THE CASE OF COMPARE WHERE BOTH
; ARG1 AND ARG2 ARE UNNORMALIZED. BOTH ARGUMENTS
; ARE NORMALIZED AS FAR AS THE LOWER BOUND ON THE EXPONENT
; ALLOWS.
;
;  ON ENTRY: U - STACK FRAME POINTER
;
;  ON EXIT:
;  IN PREDICATE COMPARES:
;       LOCATION CCREG ON THE STACCK FRAME CONTAINS THE
;  CONDITION ODES AS SET BY THE COMPARE.
;
;  IN PREDICATE COMPARES:
;       THE FIRST BYTE OF THE RESULTS FRACTION CONTAINS
;  TRUE($00) OR FALSE($FF) DEPENDING ON WHETHER THE
; PREDICATE WAS AFFIRMED OR DISAFFIRMED.
;
;       U - UNCHANGED
;       X,Y,D,CC - DESTROYED
;
BOTHUN: equ     *
;
; NORMALIZE ARG1 & ARG2
;
        leax    ARG1,u
        lbsr    LNORM
        leax    ARG2,u
;
; NORMALIZE OPERAND AND PERFORM THE COMPARE AS WITH TWO NORMALIZED
; OPERANDS
;
        bsr     NRMCMP
;
;
        rts                      ; RETURN
;
;
;
; PROCEDURE  NRMCMP
;
;    PERFORMS A MAGNITUDE COMPARE WHEN ONE OF THE OPERANDS IS
; UNNORMALIZED.
;
; ON ENTRY: X - POINTS TO THE UNORMALIZED OPERAND
;           ARG1 AND ARG2 CONTAIN THE INPUT OPERANDS
;
; ON EXIT: EITHER THE CONDITION CODES HAVE BEEN SET OR THE
;          PREDICATES AFFIRMED/DISAFIRMED DEPENDING ON
;          WHETHER OR NOT THE COMPARE IS A NON- PREDICATE
;          OR PREDICATE COMPARE.
;
NRMCMP: equ     *
;
; NORMALIZE THE UNNORMALIZED ARGUMENT.
;
        lbsr    LNORM
;
; CHECK FOR BOTH ARGUMENTS BEING ZERO
;
        lda     TYPE1,u
        adda    TYPE2,u
        cmpa    #04              ; IF A,EQ,#04  BOTH ARGUMENTS ZERO
        bne     EI0296
        bsr     CMPZER
;
; PREFORM COMPARE AS WITH 2 NORMALIZED OPERANDS.
;
        bra     EI0297           ; ELSE
EI0296:
        lbsr    MAGCMP
;
EI0297:                          ; ENDIF
;
        rts                      ; RETURN
;
;
;
;******************************************************************
;
; COMPARE STEP II
;
; PROCEDURE CMPST2
;
;   CMPST2 DECIDES WHETHER THE COMPARE IS
; A PREDICATE OR NON-PREDICATE COMPARE AND
; EITHER SETS UP THE CONDITION CODES OR
; RETURNS TRUE/FALSE DEPENDING ON THE INPUT
; PREDICATES.
;
;
;
; FIRST SEE IF COMPARE IS A NON-PREDICATE OR
; PREDICATE COMPARE
;
CMPST2: lda     FUNCT,u          ; FUNCTION CODE
;
; IF THE COMPARE IS A PREDICATE COMPARE THEN
; JUMP OVER THE CODE THAT HANDLES NON-PREDICATE
; COMPARES
;
        cmpa    #FCPCMP          ; IF A,EQ,#FCPCMP
        bne     EI0298
        bra     PCMP
;
        bra     EI0299           ; ELSE
EI0298:
        cmpa    #FCTPCM          ; IF A,EQ,#FCTPCM
        bne     EI0300
        bra     PCMP
;
EI0300:                          ; ENDIF
EI0299:                          ; ENDIF
;
;
;  B E G I N   NON-PREDICATE HANDLER
;
;
; CASE( PREDICATE BITS ) TO SEE WHICH
; CC BIT TO SET.
;
        lda     CCREG,u          ; GET CALLER'S CC REG
        anda    #$F0             ; AND OUT PREVIOUS CONDITIONS
;                                   BUT SAVE E,F,H AND I BITS
;
; CASE OF EQUAL
;
        cmpb    #EQ              ; IF B,EQ,#EQ
        bne     EI0301
        ora     #CCEQ
;
; CASE OF LT
;
        bra     EI0302           ; ELSE
EI0301:
        cmpb    #LT              ; IF B,EQ,#LT
        bne     EI0303
        ora     #CCLT
;
;   CASE OF UNORDERED
;
        bra     EI0304           ; ELSE
EI0303:
        cmpb    #UN              ; IF B,EQ,#UN
        bne     EI0305
        ora     #CCUN
        ldb     #ERRUN           ; UNOR BIT
        orb     TSTAT,u
        stb     TSTAT,u
EI0305:                          ; ENDIF  [UNORDERED]
EI0304:                          ; ENDIF  [LESS THAN]
;   IF CASE WAS > THEN ALL BITS = 0 (WHICH WAS THE INITIAL CONDITION)
EI0302:                          ; ENDIF  CASE( PREDICATE BITS )
        sta     CCREG,u          ; STORE MODIFIED CC'S
;
;
;  E N D  NON-PREDICATE HANDLER
;
;
;
; BRANCH TO RETURN
;
        bra     RET_COMPARE
;
;
;
;  B E G I N  PREDICATE HANDLER
;
; ELSE IF THE COMPARE IS A PREDICATE COMPARE
; THEN CHECK THE PREDICATE BITS AGAINST OF THE
; COMPARE AND RETURN EITHER TRUE OR FALSE
;
PCMP:   equ     *
;
;
; CHECK PREDICATES AND SET THE NE BIT PROPERLY
;
        pshs    b                ; SAVE B ON STACK
        andb    #EQ              ; CHECK EQUAL
; IFCC EQ  NOT EQUAL
        bne     EI0306
        ldb     0,s
        orb     #NE              ; SET NOT EQUAL
        stb     0,s
;
EI0306:                          ; ENDIF
;
        andb    TPARAM,u         ; CHECK PREDICATES
;
; IF PREDICATE TRUE THEN PUT $00 IN THE
; FIRST BYTE OF THE FRACTION; OTHERWISE
; IF PREDICATE IS FALSE, STORE $FF.
;
; IFCC NE  PREDICATE TRUE
        beq     EI0307
        clr     FRACTR,u
;
        bra     EI0308           ; ELSE PREDICATE  FALSE
EI0307:
        lda     #$FF
        sta     FRACTR,u
;
EI0308:                          ; ENDIF
;
; IF UNORDERED IS AFFIRMED THEN SET THE UNORDERED
; FLAG IN THE STATUS BYTE; ADDITIONALLY IF THE
; PREDICATE IS <> THEN SET THE RESULT TO TRUE
; TO GIVE THE USER THE TEST FOR A NAN I.E. IF
; A <> A RETURNS TRUE THEN 'A' IS A NAN.
;
        puls    a
        anda    #BIT0            ; CHECK UNORDERED
; IFCC NE  UNORDERED AFFIRMED
        beq     EI0309
        lda     TSTAT,u          ; SET UNORDERED FLAG
        ora     #ERRUN
        sta     TSTAT,u
;
        lda     TPARAM,u
        cmpa    #NE              ; IF A,EQ,#NE  PREDICATE IS <>
        bne     EI0310
        clr     FRACTR,u         ; SET RESULT TRUE
;
        bra     EI0311           ; ELSE
EI0310:
        cmpa    #EQ              ; IF A,NE,#EQ
        beq     EI0312
        cmpa    #UN              ; IF A,NE,#UN
        beq     EI0313
        lda     #06              ; IOP CODE
        lbsr    IOPSET
;
EI0313:                          ; ENDIF
EI0312:                          ; ENDIF
EI0311:                          ; ENDIF
;
;
EI0309:                          ; ENDIF  UNORDERED
;
;
;  E N D   PREDICATE HANDLER
;
;
;
RET_COMPARE: rts                 ; RETURN
;
;
;
;
;


;;; DISPAT.SA
;
; LINKING LOADER DEFINITONS
;
;
;
; REVISION HISTORY:
;
;  DATE         PROGRAMMER         REASON
;
;  01.JUL.80    G. STEVENS         ORIGINAL
;  28.JUL.80    G. STEVENS         TRANSPOSE TABLES
;  18.AUG.80    G. STEVENS         FIX COMPARE TABLES FOR UN ZERO
;
;**************************************************
;
;    DISPAT --
;         THIS SUBROUTINE USES THE FUNCTION CODE TO
;    SELECTION A FUNCTION TABLE. IT THEN USES THE TYPES
;    OF THE ARGUMENTS TO JUMP THROUGH THE ADDRESSES IN
;    THE FUNCTION TABLE TO THE PROPER SUBROUTINE TO
;    PERFORM THE FUNCTION.
;
;         NO REGISTERS ARE PRESERVED; ALL RELEVANT STATE
;    IS STORED IN THE STACK FRAME.
;
;***********************
;
;    ADRTBL --
;        THIS MACRO CREATES A TABLE OF ADDRESSES RELATIVE TO
;    THE START OF THE ROM. IT CAN BE CALLED WITH FROM ONE TO
;    FIVE ARGUMENTS, WHICH ARE THE ENTRY POINTS TO TABLES
;    OR ROUTINES IN THE ROM.
;
;
;    THE FOLLOWING TABLE IS INDEXED BY THE (FUNCTION NUMBER-1)
;    AND CONTAINS THE ADDRESSES OF THE FUNCTION TABLES FOR
;    EACH FLOATING-POINT OPERATION.
;
FUNTBL: equ     *
; ADRTBL ADDTBL,SUBTBL,MULTBL,DIVTBL,REMTBL
        fdb     ADDTBL-ROMSTR,SUBTBL-ROMSTR,MULTBL-ROMSTR,DIVTBL-ROMSTR,REMTBL-ROMSTR
; ADRTBL CMPTBL,CMPTBL,CMPTBL,CMPTBL,SQRTBL
        fdb     CMPTBL-ROMSTR,CMPTBL-ROMSTR,CMPTBL-ROMSTR,CMPTBL-ROMSTR,SQRTBL-ROMSTR
; ADRTBL INTTBL,FIXTBL,FIXTBL,MOVTBL,BNDTBL
        fdb     INTTBL-ROMSTR,FIXTBL-ROMSTR,FIXTBL-ROMSTR,MOVTBL-ROMSTR,BNDTBL-ROMSTR
; ADRTBL ABSTBL,NEGTBL
        fdb     ABSTBL-ROMSTR,NEGTBL-ROMSTR
; ADRTBL DECBIN,FLOAT,FLOAT
        fdb     DECBIN-ROMSTR,FLOAT-ROMSTR,FLOAT-ROMSTR
;
;
;    ENTER HERE ON DISPAT CALL
;
;        FIRST GET THE ADDRESS OF THE TABLE FOR A PARTICULAR
;    FLOATING-POINT COMMAND.
;
DISPAT: equ     *
        ldb     FUNCT,u          ; GET FUNCTION CODE
        andb    #$3F             ; MASK OUT OPCODE NBR
        cmpb    #FCSUB           ; IF B,EQ,#FCSUB
        bne     EI0314
        lda     TYPE2,u          ; CHECK FOR A NAN
        cmpa    #TYNAN           ; IF A,NE,#TYNAN  IF ARG2 IS NOT A NAN
        beq     EI0315
        lda     ARG2,u
        eora    #$80             ; FOR SUBTRACT, CHANGE SIGN
        sta     ARG2,u           ; AND ADD
EI0315:                          ; ENDIF  ARG2 NOT A NAN
EI0314:                          ; ENDIF
        leay    FUNTBL,pcr
        cmpb    #FCNOJP          ; UNLESS OPERATOR HAS NO
        bge     DSJMP            ; TABLE
        ldd     b,y              ; OFFSET OF FUNCTION LOOKUP
        leay    >ROMSTR,pcr
        leay    d,y              ; ADDR IS NOW IN Y
;
;        NOW CREATE OFFSET IN OPERATION
;   TABLE USING TYPES OF OPERANDS. IT IS
;   ASSUMED THAT A NON-EXISTENT ARGUMENT
;   HAS A TYPE OF ZERO.
;
        lda     TYPE1,u
        ldb     #5
        mul
        addb    TYPE2,u          ; OFFSET = TYP1*5 + TYP2
;
;        NOW GET PROCESSING ROUTINE OUT
;    OF OPERATION TABLE AND JSR TO IT.
;
DSJMP:  ldd     b,y
        leay    >ROMSTR,pcr
        jsr     d,y              ; JUMP TO PROCESSING SUBROUTINE
;
;   HERE IS COMMON RETURN POINT FOR  ALL
;     PROCESSING ROUTINES.
;
        rts
;
;
;******************************************
;
;        OPERATION DEFINITION TABLES
;
;        THE FOLLOWING TABLES CONTAIN ADDRESS
;    OF THE SUBROUTINES THAT OPERATE ON
;    ARGUMENTS OF VARIOUS TYPES. THE TABLES
;    ARE ORGANIZED BY COLUMNS, I.E. EACH
;    'ADRTBL' LINE IN A TABLE BELOW CORRESPONDS
;    TO A ROW IN THE TABLE IN THE MOTOROLA SPEC.
;
MULTBL: equ     *
; ADRTBL FMUL,RTZERO,RTINF,RTAR2,FMUL
        fdb     FMUL-ROMSTR,RTZERO-ROMSTR,RTINF-ROMSTR,RTAR2-ROMSTR,FMUL-ROMSTR
; ADRTBL RTZERO,RTZERO,NAN9,RTAR2,RTZERO
        fdb     RTZERO-ROMSTR,RTZERO-ROMSTR,NAN9-ROMSTR,RTAR2-ROMSTR,RTZERO-ROMSTR
; ADRTBL RTINF,NAN9,RTINF,RTAR2,RTINF
        fdb     RTINF-ROMSTR,NAN9-ROMSTR,RTINF-ROMSTR,RTAR2-ROMSTR,RTINF-ROMSTR
; ADRTBL RTAR1,RTAR1,RTAR1,RTDNAN,RTAR1
        fdb     RTAR1-ROMSTR,RTAR1-ROMSTR,RTAR1-ROMSTR,RTDNAN-ROMSTR,RTAR1-ROMSTR
; ADRTBL FMUL,RTZERO,RTINF,RTAR2,FMUL
        fdb     FMUL-ROMSTR,RTZERO-ROMSTR,RTINF-ROMSTR,RTAR2-ROMSTR,FMUL-ROMSTR
;
;    TABLE FOR ADD/SUBTRACT
;
ADDTBL: equ     *
SUBTBL: equ     *
; ADRTBL FADD,FADD,RTAR2,RTAR2,FADD
        fdb     FADD-ROMSTR,FADD-ROMSTR,RTAR2-ROMSTR,RTAR2-ROMSTR,FADD-ROMSTR
; ADRTBL FADD,CHKZER,RTAR2,RTAR2,RTAR2
        fdb     FADD-ROMSTR,CHKZER-ROMSTR,RTAR2-ROMSTR,RTAR2-ROMSTR,RTAR2-ROMSTR
; ADRTBL RTAR1,RTAR1,CHKINF,RTAR2,RTAR1
        fdb     RTAR1-ROMSTR,RTAR1-ROMSTR,CHKINF-ROMSTR,RTAR2-ROMSTR,RTAR1-ROMSTR
; ADRTBL RTAR1,RTAR1,RTAR1,RTDNAN,RTAR1
        fdb     RTAR1-ROMSTR,RTAR1-ROMSTR,RTAR1-ROMSTR,RTDNAN-ROMSTR,RTAR1-ROMSTR
; ADRTBL FADD,RTAR1,RTAR2,RTAR2,FADD
        fdb     FADD-ROMSTR,RTAR1-ROMSTR,RTAR2-ROMSTR,RTAR2-ROMSTR,FADD-ROMSTR
;
;   TABLE FOR DIVISION
;
DIVTBL: equ     *
; ADRTBL FDIV,DIVZER,RTZERO,RTAR2,NAN4
        fdb     FDIV-ROMSTR,DIVZER-ROMSTR,RTZERO-ROMSTR,RTAR2-ROMSTR,NAN4-ROMSTR
; ADRTBL RTZERO,NAN4,RTZERO,RTAR2,RTZERO
        fdb     RTZERO-ROMSTR,NAN4-ROMSTR,RTZERO-ROMSTR,RTAR2-ROMSTR,RTZERO-ROMSTR
; ADRTBL RTINF,RTINF,NAN4,RTAR2,RTINF
        fdb     RTINF-ROMSTR,RTINF-ROMSTR,NAN4-ROMSTR,RTAR2-ROMSTR,RTINF-ROMSTR
; ADRTBL RTAR1,RTAR1,RTAR1,RTDNAN,RTAR1
        fdb     RTAR1-ROMSTR,RTAR1-ROMSTR,RTAR1-ROMSTR,RTDNAN-ROMSTR,RTAR1-ROMSTR
; ADRTBL FDIV,DIVZER,RTZERO,RTAR2,NAN4
        fdb     FDIV-ROMSTR,DIVZER-ROMSTR,RTZERO-ROMSTR,RTAR2-ROMSTR,NAN4-ROMSTR
;
;    TABLE FOR REMAINDER
;
REMTBL: equ     *
; ADRTBL FREM,NAN10,RTAR1,RTAR2,NAN10
        fdb     FREM-ROMSTR,NAN10-ROMSTR,RTAR1-ROMSTR,RTAR2-ROMSTR,NAN10-ROMSTR
; ADRTBL RTAR1,NAN10,RTAR1,RTAR2,NAN10
        fdb     RTAR1-ROMSTR,NAN10-ROMSTR,RTAR1-ROMSTR,RTAR2-ROMSTR,NAN10-ROMSTR
; ADRTBL NAN10,NAN10,NAN10,RTAR2,NAN10
        fdb     NAN10-ROMSTR,NAN10-ROMSTR,NAN10-ROMSTR,RTAR2-ROMSTR,NAN10-ROMSTR
; ADRTBL RTAR1,RTAR1,RTAR1,RTDNAN,RTAR1
        fdb     RTAR1-ROMSTR,RTAR1-ROMSTR,RTAR1-ROMSTR,RTDNAN-ROMSTR,RTAR1-ROMSTR
; ADRTBL FREM,NAN10,RTAR1,RTAR2,NAN10
        fdb     FREM-ROMSTR,NAN10-ROMSTR,RTAR1-ROMSTR,RTAR2-ROMSTR,NAN10-ROMSTR
;
;    TABLE FOR SQUARE ROOT
;
SQRTBL: equ     *
; ADRTBL FSQRT,RTAR2,SQINCK,RTAR2,NAN1
        fdb     FSQRT-ROMSTR,RTAR2-ROMSTR,SQINCK-ROMSTR,RTAR2-ROMSTR,NAN1-ROMSTR
;
;   TABLE INTEGER PART
;
INTTBL: equ     *
; ADRTBL GETINT,RTAR2,RTAR2,RTAR2,GETINT
        fdb     GETINT-ROMSTR,RTAR2-ROMSTR,RTAR2-ROMSTR,RTAR2-ROMSTR,GETINT-ROMSTR
;
;   TABLE FOR ALL FOUR COMPARE OPERATIONS
;
CMPTBL: equ     *
; ADRTBL MAGCMP,MAGCMP,INFAR2,NANCMP,ARG2UN
        fdb     MAGCMP-ROMSTR,MAGCMP-ROMSTR,INFAR2-ROMSTR,NANCMP-ROMSTR,ARG2UN-ROMSTR
; ADRTBL MAGCMP,CMPZER,INFAR2,NANCMP,ARG2UN
        fdb     MAGCMP-ROMSTR,CMPZER-ROMSTR,INFAR2-ROMSTR,NANCMP-ROMSTR,ARG2UN-ROMSTR
; ADRTBL INFAR1,INFAR1,CMPINF,NANCMP,INFAR1
        fdb     INFAR1-ROMSTR,INFAR1-ROMSTR,CMPINF-ROMSTR,NANCMP-ROMSTR,INFAR1-ROMSTR
; ADRTBL NANCMP,NANCMP,NANCMP,NANCMP,NANCMP
        fdb     NANCMP-ROMSTR,NANCMP-ROMSTR,NANCMP-ROMSTR,NANCMP-ROMSTR,NANCMP-ROMSTR
; ADRTBL ARG1UN,ARG1UN,INFAR2,NANCMP,BOTHUN
        fdb     ARG1UN-ROMSTR,ARG1UN-ROMSTR,INFAR2-ROMSTR,NANCMP-ROMSTR,BOTHUN-ROMSTR
;
;   TABLE FOR FP-TO-BINARY INTEGER
;
FIXTBL: equ     *
; ADRTBL FFIX,FIXZER,BIGINT,FIXNAN,FFIX
        fdb     FFIX-ROMSTR,FIXZER-ROMSTR,BIGINT-ROMSTR,FIXNAN-ROMSTR,FFIX-ROMSTR
;
;    TABLE FOR FP TO DECIMAL STRING CONVERSION
;
BNDTBL: equ     *
; ADRTBL BDCNVT,OUTNDC,OUTNDC,OUTNDC,BDCNVT
        fdb     BDCNVT-ROMSTR,OUTNDC-ROMSTR,OUTNDC-ROMSTR,OUTNDC-ROMSTR,BDCNVT-ROMSTR
;
;     TABLE FOR MOVE OPERATION
;
MOVTBL: equ     *
; ADRTBL FMOVE,RTAR2,RTAR2,RTAR2,MOVUN
        fdb     FMOVE-ROMSTR,RTAR2-ROMSTR,RTAR2-ROMSTR,RTAR2-ROMSTR,MOVUN-ROMSTR
;
; TABLE FOR ABSOLUTE VALUE FUNCTION
;
ABSTBL: equ     *
; ADRTBL FABS,FABS,FABS,RTAR2,FABS
        fdb     FABS-ROMSTR,FABS-ROMSTR,FABS-ROMSTR,RTAR2-ROMSTR,FABS-ROMSTR
;
; TABLE FOR NEGATE FUNTION FUNCTION
;
NEGTBL: equ     *
; ADRTBL FNEG,FNEG,FNEG,RTAR2,FNEG
        fdb     FNEG-ROMSTR,FNEG-ROMSTR,FNEG-ROMSTR,RTAR2-ROMSTR,FNEG-ROMSTR
;


;;; MVABSNEG.SA
;
; LINKING LOADER DEFINITIONS
;
;
;
; REVISION HISTORY:
;   DATE        PROGRAMMER     REASON
; 30.MAY.80     G. STEVENS     ORIGINAL
; 07.JUL.80     G. STEVENS     FIX MOVE FCN.
; 07.AUG.80     G. STEVENS     FIX NEG FCN( MAKE IT REALLY NEG)
; 08.AUG.80     G. STEVENS     FIX CONTROL FLOW IN MOVUN
; 11.AUG.80     G. STEVENS     SET UP RPREC IN FMOVE
; 13.AUG.80     G. STEVENS     REMOVE SET RPREC IN MOVE
; 14.AUG.80     G. STEVENS     UNMOVE HANDLES DENORMALIZED PROPERLY
; 14.AUG.80     G. STEVENS     REMOVE ANY SIZE CHECKS IN FMOVE
; 18.AUG.80     G. STEVENS     ABS & NEG INVOKE RTAR2 SOLVING UNFL PROBB.B
;
;
; LOCAL EQUATE
;
DSTSIZ: equ     BIT0+BIT1+BIT2
;
;
; HERE IS THE TWO ROUTINE THAT MAKE UP THE MOVE
; MOVE FUNCTION. PROCEDURE A HANDLES MOVES WHEN
; THE OPERANDS ARE BOTH NORMALIZED. PROCEDURE B
; HANDLES THE CASE WHERE THE OPERANDS ARE UNORMALIZED
;
;*****************************************************************
;
; PROCEDURE  B:
;
; PROCEDURE  UNMOVE
;
;        UNMOVE CONVERTS AN UNNORMALIZED FLOATING OPERAND
; ON THE STACK FRAME FROM ONE PRECISION TO ANOTHER. THE
; PRECISIONS OF THE SOURCE AND DESTINATION ARE CONTAINED
; IN THE TPARAM LOCATION ON THE STACK FRAME.
;
;  ON ENTRY:
;       ARG2 CONTAINS THE INPUT ARGUMENT
;
;  ON EXIT:
;       RESULT CONTAINS THE CONVERTED VALUE
;       U - UNCHANGED
;       D,X,Y,CC - DESTROYED
;
MOVUN:  equ     *
;
; COMPARE SIZE OF SOURCE AND SIZE OF DESTINATION
;
        ldb     TPARAM+1,u       ; SIZE WORD
        lda     #16
        mul
        ldb     TPARAM+1,u
        andb    #07              ; DESTINATION SIZE IN B
;
; IF THE MOVE IS SINGLE TO DOUBLE THEN SIGNAL INVALID
; OPERATION IOP = 15.
;
        cmpd    #(SIN/2*256+DBL/2) ; IF D,EQ,#(SIN/2*256+DBL/2)
        bne     EI0316
; IOP 15
; CHECK FOR ILLEGAL CASES
; NOT ILLEGAL
        lda     #(15)
        lbsr    IOPSUB           ; SET IOP CODE,IOP BIT & RETURN A NAN
;
;
; ELSE IF THE MOVE IS FROM EXTENDED TO SINGLE OR DOUBLE
; ANS THE ARGUMENT IS NOT DENORMALIZED THEN SIGNAL INVALID
; OPERATION IOP = 16.
;
        bra     EI0317           ; ELSE
EI0316:
        cmpa    #(EXT/2)         ; IF A,GE,#(EXT/2)  SOURCE = SINGLE
        blt     EI0318
        cmpb    #(EXT/2)         ; IF B,LT,#(EXT/2)  DESTINATION = DOUBLE
        bge     EI0319
        leax    ARG2,u
        lsla                     ; DOUBLE SOURCE INDEX
        lbsr    ISDNRM           ; CHECK FOR DENORMALIZED
; IFCC NE  NOT DENORMALIZED
        beq     EI0320
; IOP 16
; CHECK FOR ILLEGAL CASES
; NOT ILLEGAL
        lda     #(16)
        lbsr    IOPSUB           ; SET IOP CODE,IOP BIT & RETURN A NAN
;
        bra     RET_MVABSNEG     ; RETURN
;
EI0320:                          ; ENDIF
EI0319:                          ; ENDIF
EI0318:                          ; ENDIF
;
;
; ELSE IF NONE OF THE ABOVE INVOKE THE REGULAR MOVE
; PROCEDURE.
;
        bsr     FMOVE
;
EI0317:                          ; ENDIF
;
RET_MVABSNEG: equ *
;
        rts                      ; RETURN
;
;
; PROCEDURE A: OPERANDS NORMALIZED
;
; PROCEDURE AFMOVE
;
;      AFMOVE VONVERTS NORMALIZED FLOATING OPERANDS
; ON THE STACK FRAME FROM ONE PRECISION TO ANOTHER
; THE PRECISIONS OF THE SOURCE AND DESTINATION ARE
; CONTAINED IN THE TPARAM+1 LOCATION ON THE STACK
; FRAME. IF THE PRECISION OF THE SOURCE AND DESTINATION
; ARE THE SAME THEN NO STACK FRAME IS BUILT SINCE NO REAL
; CONVERSION IS NECESSARY.
;
; ON ENTRY:
;      ARG2 CONTAINS THE INPUT ARGUMENT
;      U - CONTAINS THE POINTER TO THE STACK FRAME
;
; ON EXIT:
;      RESULT CONTAINS THE CONVERTED VALUE
;      U - UNCHANGED
;      A,B,X,Y,CC - DESTROYED
;
FMOVE:  equ     *
;
;
; MOVE INPUT ARGUMENT( ARG2 ) TO THE STACK FRAME RESULT
;
        leax    ARG2,u           ; INPUT ARGUMENT
        leay    RESULT,u         ; DESTINATION
        lbsr    FPMOVE
;
; IF THE DESTINATION IS SHORTER THAN THE SOURCE THEN
; ROUNDING AND OVERFLOW/UNDERFLOW CHECKS MUST BE PERFORMED
;
        lda     TPARAM+1,u       ; SIZE BYTE
        anda    #DSTSIZ          ; DESTINATION SIZE
;
; OR BYTES BEYOND THE PRECISION OF DEST. INTO THE STICKY
; BYTE
;
        leay    >CLTBL,pcr
        ldb     a,y              ; POSITON OF G- BYTE
        incb                     ; BUMP POINTER PAST G-BYTE
        clra
WH0321:
        cmpb    #ARGSIZ-1        ; WHILE B,LT,(#ARGSIZ-1)
        bge     EW0322
        ora     b,x              ; OR THE BYTES
        incb
;
        bra     WH0321           ; ENDWH
EW0322:
        sta     STIKY,u          ; SET UP STIKY
;
        lbsr    CHKUNF           ; CHECK FOR UNDERFLOW
;
; IF UNDERFLOW = TRUE AND THE TRAP IS ENABLED THEN DELIVER
; THE RESULT IN INTERNAL FORMAT ROUNDED TO THE PRECISON
; OF THE DESTINTION TO THE TRAP HANDLER.
;
; IFCC EQ  UNDERFLOW = TRUE
        bne     EI0323
        ldx     PFPCB,u          ; POINTER TO FPCB
        lda     ENB,x            ; ENABLE BYTE
        anda    #ENBUNF          ; UNDERFLOW TRAP ENABLE
; IFCC NE  TRAP ENABLED
        beq     EI0324
        leax    RESULT,u
        lbsr    ADBIAS           ; WRAP AROUND EXPONENT
        lbsr    ROUND            ; ROUND RESULT
;
; ELSE IF UNDERFLOW = TRUE BUT TRAP IS DISABLED THEN
; UNDERFLOW_NO_TRAP.
;
        bra     EI0325           ; ELSE TRAP  DISABLED
EI0324:
        lbsr    UNFLNT
;
EI0325:                          ; ENDIF
;
; ELSE IF UNDERFLOW /=  TRUE THEN JUST ROUND RESULT
; TO THE PRECISION OF THE DESTINATION
;
        bra     EI0326           ; ELSE UNDERFLOW  /= TRUE
EI0323:
        leax    RESULT,u
        lbsr    ROUND            ; ROUND RESULT
;
EI0326:                          ; ENDIF  UNDERFLOW = TRUE
;
; POST ROUND CHECKS
;
        lbsr    CKINVD           ; CHECK FOR INVALID OPERATION
;
        lbsr    CHKOVF
;
; IF OVERFLOW = TRUE AND TRAP IS ENABLED THEN DELIVER THE
; RESULT IN INTERNAL FORMAT ROUNDED TO THE PRECISION OF
; THE DESTINATION.
;
; IFCC EQ  OVERFLOW = TRUE
        bne     EI0327
        ldx     PFPCB,u          ; POINTER TO FPCB
        lda     ENB,x            ; ENABLE BYTE
        anda    #ENBOVF          ; OVERFLOW TRAP ENABLE
; IFCC NE  TRAP ENABLED
        beq     EI0328
        lbsr    SUBIAS
;
; ELSE IF OVERFLOW = TRUE BUT TRAP IS DISABLED THEN
; INVOKE OVERFLOW_NO_TRAP.
;
        bra     EI0329           ; ELSE TRAP  DISABLED
EI0328:
        lbsr    OVFLNT
;
EI0329:                          ; ENDIF  TRAP ENABLED
;
EI0327:                          ; ENDIF  OVERFLOW = TRUE
;
; ELSE IF THE DESTINATION IS LARGER THEN THE SOURCE THEN
; THE MOVE IS EXACT.
;
;
;
        rts                      ; RETURN
;
;
;
;****************************************************************
;
;   ABSOLUTE VALUE AND NEGATE FUNCTIONS
;
;*****************************************************************
;
; PROCEDURE  FABS
;
;      FABS RETURNS AS ITS RESULT THE ABSOLUTE VALUE
; OF THE FLOATING PT. VALUE IN ARG2 ON THE STACK FRAME.
;
; ON ENTRY: ARG2 CONTAINS INPUT ARGUMENT
;           U - POINTER TO THE STACK FRAME
;
; ON EXIT: RESULT CONTAINS THE ABSOLUTE VALUE OF THE INPUT
;          U - UNCHANGED
;          X,Y,D,CC - DESTROYED
;
; OPERATION:
;      THE INPUT IS COPIED TO THE RESULT AND THE SIGN OF THE
; RESULT IS SET TO $00 OR PLUS.
;
;
FABS:   equ     *
;
        lbsr    RTAR2            ; MOVE ARG2 TO THE RESULT
;
; MAKE SIGN POSITIVE
;
        clr     SIGNR,u
;
        rts                      ; RETURN
;
;
;****************************************************************
;
;
; PROCEDURE  FNEG
;
;      FNEG RETURNS AS ITS RESULT THE NEGATIVE
; OF THE FLOATING PT. VALUE IN ARG2 ON THE STACK FRAME.
;
; ON ENTRY: ARG2 CONTAINS INPUT ARGUMENT
;           U - POINTER TO THE STACK FRAME
;
; ON EXIT: RESULT CONTAINS THE ABSOLUTE VALUE OF THE INPUT
;          U - UNCHANGED
;          X,Y,D,CC - DESTROYED
;
; OPERATION:
;      THE INPUT IS COPIED TO THE RESULT AND THE SIGN OF THE
; RESULT IS COMPLEMENTED.
;
;
FNEG:   equ     *
;
        lbsr    RTAR2            ; RETURN ARG2 IN THE RESULT
;
; COMPLEMENT THE SIGN
;
        lda     SIGNR,u
        eora    #$80
        sta     SIGNR,u
;
        rts                      ; RETURN
;
;


;;; FMULDV.SA
;
;      DEFINE EXTERNAL REFERENCES
;
;
;
;
;    REVISION HISTORY:
;      DATE         PROGRAMMER          REASON
;
;    23.MAY.80      G.WALKER            ORIGINAL
;     1.JUL.80      G.WALKER            CODE COMPACTION
;    13.JUL.80      G.WALKER            SPEED & SHRINK
;    17.JUL.80      G.WALKER            MORE SHRINK BY JOEL
;    14.AUG.80      G.WALKER            DISALLOW NORMAL ZERO AS RESULT
;    06.OCT.80      G.WALKER            ALLOW CALC. WHEN RESULT IS ZERO
;    14.OCT.80      G.WALKER            CALCULATE FULL RESULT PRECISION
;    16.DEC.80      G.WALKER            CORRECT STICKY LOOP INDEX
;
;**********************************************************
;
;    FMUL --
;          THIS SUBROUTINE MULTIPLIES ARG1 AND ARG2 FROM
;    THE STACK FRAME, LEAVING THE PRODUCT IN RESULT.
;
;    THE RESULT SIGN IS THE EXCLUSIVE-OR OF THE SIGNS
;    OF THE TWO ARGUMENTS. THE RESULT EXPONENT IS THE SUM
;    OF THE TWO ARGUMENT EXPONENTS. (IT IS DECREMENTED BY
;    ONE TO ADJUST THE RADIX POINT OF THE RESULT MANTISSA.)
;    THE RESULT MANTISSA IS THE PRODUCT OF THE TWO
;    ARGUMENT MANTISSAS CALCULATED TO FULL PRECISION AND THEN
;    ROUNDED TO THE PRECISION OF THE ARGUMENTS.
;
;
;    THE MULTIPLICATION ALGORITHM IS:
;
;    *****   STAY TUNED *******
;
;
;    LOCAL STACK USAGE:      (OFFSET)
;       COL (0): INDEX TO POSITION IN RESULT MANTISSA
;        AI (1): INDEX TO BYTE IN ARG 1 MANTISSA TO BE MULTIPLIED
;    MAXNDX (2): MAXIMUM INDEX INTO ARGUMENT PRECISION (SIGNIFICANT BYTE)
;    TMPRSL (3): 21-BYTE TEMPORARY RESULT (CALC. EXACTLY)
;
;    REGISTER USAGE:
;       D -- ARITHMETIC CALC. AND OFFSET INDEXING
;       Y -- ADDR. OF BYTE IN ARG2
;       X -- ADDR. OF BYTE IN ARG1
;       U -- STACK FRAME POINTER AND INDEX INTO RESULT
;       S -- STACK TOP POINTER
;
COL:    equ     0
AI:     equ     1
MAXNDX: equ     2
TMPRSL: equ     3
;
;************
;
;     TABLE OF MAXIMUM INDEXES FOR ARGUMENT MANTISSAS
;  OF THE GIVEN PRECISION.
;
CARRY:  equ     22               ; CARRY WORD OF A ROW
CNT:    equ     24               ; WORDS TO GO IN A ROW
PAD1:   equ     25               ; BYTES UNDER THE PADDING
PAD2:   equ     26
ARG2E:  equ     27               ; END OF ARG2
FMLOCL: equ     29               ; SIZE OF LOCAL STORAGE
NDXTAB: fcb     2                ; SINGLE
        fcb     6                ; DOUBLE
        fcb     7                ; EXTENDED
        fcb     2                ; EXT. FORCED SINGLE
        fcb     6                ; EXT. FORCED DOUBLE
;
FMUL:   equ     *
        leas    -FMLOCL,s        ; RESERVE LOCAL STORAGE
        lda     RPREC,u          ; GET MANT. SIZE INDEX
        lsra                     ; DIVIDED BY 2
        leax    NDXTAB,pcr
        ldb     a,x              ; GET MAX. INDEX INTO MANTISSA FROM TABLE
        stb     MAXNDX,s         ; & SAVE ON STACK
;
        lda     ARG1,u           ; SIGN OF RESULT IS
        eora    ARG2,u           ; EXOR OF ARG SIGNS
        sta     TMPRSL+SIGN,s
;
        ldd     EXP1,u           ; EXP OF RESULT IS
        addd    EXP2,u           ; SUM OF ARG EXPS
        addd    #1
        std     TMPRSL+EXP,s
;
;     CLEAR OUT TEMP. RESULT MANTISSA
;
        clrd
        clrw
        stq     TMPRSL+FRACT,s
        stq     TMPRSL+FRACT+4,s
        stq     TMPRSL+FRACT+8,s
        stq     TMPRSL+FRACT+12,s
;
;    MULTIPLY MANTISSAS BY 16-BIT WORDS, ROW BY ROW: FOR EACH WORD
;  OF ARG1 FROM THE RIGHT, ADD IT TIMES ARG2 INTO THE RESULT. MULD
;  IS SIGNED: A NEGATIVE OPERAND ADDS THE OTHER INTO THE HIGH WORD.
;  AN ODD-LENGTH MANTISSA IS PADDED WITH A ZERO BYTE FOR THE MULTIPLY.
;
        ldb     MAXNDX,s
        incb                     ; BYTES PER MANTISSA
        bitb    #1
        beq     FMEVEN
        leax    FRACT1,u
        lda     b,x
        sta     PAD1,s
        clr     b,x
        leax    FRACT2,u
        lda     b,x
        sta     PAD2,s
        clr     b,x
FMEVEN: incb
        lsrb
        stb     COL,s            ; WORDS PER MANTISSA
        stb     AI,s             ; ROWS TO GO
        aslb
        leay    FRACT2,u
        leay    b,y
        sty     ARG2E,s          ; END OF ARG2
        leax    FRACT1,u
        abx                      ; END OF ARG1
        leau    TMPRSL+FRACT,s
        aslb
        leau    b,u              ; END OF RESULT
FMROW:  leax    -2,x             ; NEXT ARG1 WORD
        clrd
        std     CARRY,s
        lda     COL,s
        sta     CNT,s
        ldy     ARG2E,s
FMCOL:  ldd     ,x
        muld    ,--y
        tst     ,x
        bpl     FMPOS1
        addd    ,y
FMPOS1: tst     ,y
        bpl     FMPOS2
        addd    ,x
FMPOS2: addw    ,--u
        adcd    #0
        addw    CARRY,s
        adcd    #0
        stw     ,u
        std     CARRY,s
        dec     CNT,s
        bne     FMCOL
        ldd     CARRY,s
        std     ,--u             ; TOP WORD OF ROW
        ldb     COL,s
        aslb
        leau    b,u              ; END OF NEXT ROW
        dec     AI,s
        bne     FMROW
        leau    -FRACT1,x        ; RESTORE STACK FRAME POINTER
        ldb     MAXNDX,s
        incb
        bitb    #1
        beq     FMNOPD
        leax    FRACT1,u         ; RESTORE THE PAD BYTES
        lda     PAD1,s
        sta     b,x
        leax    FRACT2,u
        lda     PAD2,s
        sta     b,x
FMNOPD:
        leax    TMPRSL,s         ; POINT X TO RESULT
;
        lda     FRACT,x
; IFCC GE  UNLESS MS-BIT IS A 1
        blt     EI0338
        lbsr    NORM1            ; NORMALIZE RESULT
EI0338:                          ; ENDIF
;
;    ADJUST EXPONENT SO THAT A NORMAL ZERO
;  WILL NOT SLIP BY, I.E. FORCE AN UNDERFLOW IN
;  THE CASE THAT MULTIPLY PRODUCES A ZERO RESULT.
;
        ldd     EXP,x            ; IS RESULT EXPONENT MINIMUM?
        cmpd    #$8000           ; IF D,EQ,#$8000
        bne     EI0339
        lbsr    DNORM1           ; ADJUST SO IT IS'NT MINIMUM.
EI0339:                          ; ENDIF
;
;       'OR' BYTES BELOW GUARD BYTE INTO STICKY BYTE.
;
        leax    FRACT,x          ; POINT TO TEMP. RSLT FRACTION
        ldb     RPREC,u
        leay    >GOSET,pcr
        lsrb
        leay    b,y              ; POINT Y TO INDEX OF GUARD BYTE
        ldb     MAXNDX,s
        aslb                     ; START OR'ING AT RIGHTMOST BYTE
        incb                     ; WHICH IS ONE BEYOND 2*MAXNDX
        clra                     ; INITIAL SITCKY IS ZERO
WH0340:
        cmpb    0,y              ; WHILE B,GT,(0,Y)
        ble     EW0341
        ora     b,x
        decb
        bra     WH0340           ; ENDWH
EW0341:
        sta     STIKY,u
        leax    -FRACT,x         ; POINT TO ENTIRE RESULT
;
;        COPY TEMPORARY RESULT ONTO STACK FRAME.
;
        leay    RESULT,u
        lbsr    FPMOVE
;
;   ROUND RESULT AND CHECK
;    FOR EXCEPTIONAL CONDITIONS
;
        lbsr    VALID            ; VALIDATE RESULT
        leas    FMLOCL,s         ; REMOVE LOCAL STORAGE
        rts
;
;*****************************************************
;
;    FDIV --
;        DIVIDES ARG1 BY ARG2 AND STORES QUOTIENT IN
;    RESULT. RESULT SIGN IS EXCLUSIVE-OR OF THE
;    ARGUMENT SIGNS. RESULT EXPONENT IS EXP1 -EXP2.
;    THE RESULT FRACTION IS FORMED BY DIVIDING THE
;    FRACT1 BY FRACT2 USING A MODIFIED NON-RESTORING
;    BINARY DIVISION SIMILAR TO THAT IN
;        GESCHWIND AND MCKLUSKEY, "DESIGN OF DIGITAL
;    COMPUTERS", PP. 278 FF.
;
;    LOCAL STORAGE:
;      FRCSIZ (0) -- NUMBER OF BYTES IN FRACTION
;      FRBITS (1) -- NUMBER BITS (+ GUARD) IN FRACT.
;      VBIT (2)  -- CARRY OUT OF HIGH-ORDER DIVIDEND
;      RSIND (3) -- INDEX OF RESULT BYTE RECEIVING
;                   CURRENTLY GENERATED QUOTIENT BIT
;      RSBIT (4) -- BIT MASK FOR QUOTIENT BIT BEING
;                   GENERATED
;      BITCNT (5) -- COUNT OF QUOTIENT BITS GENERATED
;
FRCSIZ: equ     0
FRBITS_FMULDV: equ 1
VBIT_FMULDV: equ 2
RSIND:  equ     3
RSBIT:  equ     4
BITCNT_FMULDV: equ 5
FQQ:    equ     2                ; FAST PATH: QUOTIENT DIGIT
FQYT:   equ     3                ; TOP WORD OF DIVISOR, HALVED
FQC:    equ     5                ; WHOLE QUOTIENT BYTES
FQK:    equ     6                ; QUOTIENT BYTE
FQSAV:  equ     7                ; BYTE UNDER THE REMAINDER WINDOW
FDLOCL: equ     8
;
;
FDIV:   equ     *
        leas    -FDLOCL,s        ; RESERVE LOCAL STORAGE
        lda     RPREC,u
        lsra
        leax    >FRCTAB,pcr      ; GET LARGEST INDEX TO FRACTION
        ldb     a,x
        decb                     ; CHANGE BYTE COUNT TO INDEX
        stb     FRCSIZ,s
        leax    >BITTBL,pcr
        ldb     a,x
        stb     FRBITS_FMULDV,s  ; STORE FRACTION BIT COUNT
;
;       CREATE RESULT SIGN
;
        lda     ARG1,u
        eora    ARG2,u
        sta     RESULT,u
;
;       CREATE RESULT EXPONENT AS DIFFERENCE OF
;    ARGUMENT EXPONENTS.
;
        ldd     EXP1,u
        subd    EXP2,u
        std     EXPR,u
;
;        DIVIDE FRACT1 BY FRACT2. THE RESULT FRACTION IS
;    CLEARED AND QUOTIENT BITS ARE DIRECTLY INSERTED INTO
;    THE PROPER PLACE IN THE RESULT. THE NUMBER OF BITS
;    GENERATED IS THE SIGNFICANT BITS + 1 GUARD BIT +
;    1 ROUND BIT (IN CASE OF POSSIBLE LEFT SHIFT). IF
;    THE DIVIDEND IS NON-ZERO AT THAT POINT, THEN THE
;    STICKY BYTE IS ALSO SET NON-ZERO.
;
        leax    FRACT1,u
        leay    FRACT2,u
        leau    FRACTR,u
;
;
;    FAST PATH FOR A NORMALIZED DIVISOR: LONG DIVISION A BYTE AT A
;  TIME IN THE DIVIDEND ITSELF, EACH QUOTIENT BYTE ESTIMATED BY DIVQ
;  AND CORRECTED BY AN EXACT MULTIPLY AND SUBTRACT. IT LEAVES THE SAME
;  QUOTIENT BITS AND DIVIDEND AS THE BIT LOOP BELOW.
;
        tst     ,y               ; DIVISOR NORMALIZED?
        lbpl    FDSLOW
        ldb     FRCSIZ,s
        incb
FQZCHK: cmpb    #9               ; BYTES BEYOND PRECISION ALL ZERO?
        bhs     FQZR
        tst     b,x
        lbne    FDSLOW
        tst     b,y
        lbne    FDSLOW
        incb
        bra     FQZCHK
FQZR:   ldb     #8               ; RESULT FRACTION ALL ZERO?
FQZR1:  tst     b,u
        lbne    FDSLOW
        decb
        bpl     FQZR1
        ldd     ,y
        lsrd
        std     FQYT,s           ; TOP WORD OF DIVISOR, HALVED
        lda     -1,x
        sta     FQSAV,s          ; BYTE UNDER THE REMAINDER WINDOW
        lda     FRBITS_FMULDV,s
        deca
        lsra
        lsra
        lsra
        sta     FQC,s            ; WHOLE QUOTIENT BYTES
;
;    FIRST BIT: SUBTRACT THE DIVISOR IF IT FITS.
;
        ldb     FRCSIZ,s
        incb
        andcc   #$FE
FQSUB:  decb
        lda     b,x
        sbca    b,y
        sta     b,x
        tstb
        bne     FQSUB
        lda     #1
        bcc     FQQ0
        ldb     FRCSIZ,s
        incb
        andcc   #$FE
FQADD0: decb
        lda     b,x
        adca    b,y
        sta     b,x
        tstb
        bne     FQADD0
        clra
FQQ0:   sta     ,u
        clr     -1,x             ; TOP OF REMAINDER WINDOW
        clr     FQK,s            ; QUOTIENT BYTE 0
        lda     FRBITS_FMULDV,s
        deca
        anda    #7
        beq     FQNEXT           ; NO SHORT STEP
FQSH1:  ldb     FRCSIZ,s         ; REMAINDER TIMES 2^A
        andcc   #$FE
FQSH2:  rol     b,x
        decb
        bpl     FQSH2
        rol     -1,x
        deca
        bne     FQSH1
        bra     FQDIG
FQNEXT: inc     FQK,s
        lda     FQK,s
        cmpa    FQC,s
        lbhi    FQDONE
        ldb     FRCSIZ,s         ; REMAINDER TIMES 256
        incb
        leau    -1,x
FQSL:   lda     1,u
        sta     ,u+
        decb
        bne     FQSL
        clr     ,u
FQDIG:  ldb     -1,x
        clra
        ldw     ,x
        lsrd
        rorw                     ; TOP 24 BITS OF WINDOW, HALVED
        divq    FQYT,s
        incw                     ; AT LEAST THE TRUE DIGIT
        cmpw    #255
        bls     FQD1
        ldw     #255
FQD1:   stf     FQQ,s
        ldb     FRCSIZ,s
        incb
        leau    b,y              ; END OF DIVISOR
        leax    b,x              ; END OF WINDOW
        tfr     b,f
        clre
FQD2:   lda     FQQ,s
        ldb     ,-u
        mul
        addr    e,b
        adca    #0
        tfr     a,e
        lda     ,-x
        subr    b,a
        sta     ,x
        bcc     FQD3
        ince
FQD3:   decf
        bne     FQD2
        lda     ,-x
        subr    e,a
        sta     ,x
        bcc     FQD5
FQD4:   dec     FQQ,s            ; TOO BIG: ADD THE DIVISOR BACK
        ldb     FRCSIZ,s
        incb
        leau    b,y
        leax    FRACT1-FRACT2,y
        leax    b,x
        tfr     b,f
        andcc   #$FE
FQD6:   lda     ,-x
        adca    ,-u
        sta     ,x
        decf
        bne     FQD6
        lda     ,-x
        adca    #0
        sta     ,x
        bcc     FQD4
FQD5:   leax    FRACT1-FRACT2,y
        leau    FRACTR-FRACT2,y
        ldb     FQK,s
        bne     FQD7
        lda     ,u               ; FIRST BIT, THEN THE SHORT STEP
        ldb     FRBITS_FMULDV,s
        decb
        andb    #7
FQD8:   lsla
        decb
        bne     FQD8
        ora     FQQ,s
        sta     ,u
        lbra    FQNEXT
FQD7:   lda     FQQ,s
        sta     b,u
        lbra    FQNEXT
;
;    LEFT-ALIGN THE QUOTIENT; THE DIVIDEND IS LEFT AS TWICE THE
;  REMAINDER.
;
FQDONE: leau    FRACTR-FRACT2,y
        lda     FRBITS_FMULDV,s
        deca
        anda    #7
        nega
        adda    #7
        beq     FQXR
FQAL1:  ldb     FQC,s
        andcc   #$FE
FQAL2:  rol     b,u
        decb
        bpl     FQAL2
        deca
        bne     FQAL1
FQXR:   ldb     FRCSIZ,s
        andcc   #$FE
FQX1:   rol     b,x
        decb
        bpl     FQX1
        lda     FQSAV,s
        sta     -1,x
        lbra    EW0343
;
FDSLOW: equ     *
        lda     #$80             ; INITIAL QUOTIENT BIT MASK
        sta     RSBIT,s
        clra
        sta     VBIT_FMULDV,s    ; NO INITIAL CARRY
        sta     BITCNT_FMULDV,s  ; INITIALIZE BIT COUNT
        sta     RSIND,s          ; INITIALIZE QUOTIENT BYTE TO GENERATE
WH0342:
        cmpa    FRBITS_FMULDV,s  ; WHILE A,LT,(FRBITS_FMULDV,S)  LOOP TO GENERATE QUOTIENT BITS
        bge     EW0343
        tst     VBIT_FMULDV,s    ; IFTST (VBIT_FMULDV,S),EQ,#0  IF CARRY OUT IS ZERO, COMPARE FRACTIONS
        bne     EI0344
        clra
        ldb     a,x
WH0345:
        cmpb    a,y              ; WHILE B,EQ,(A,Y)  UNLESS BYTES ARE UNEQUAL
        bne     EW0346
        cmpa    FRCSIZ,s         ; IF ALL BYTES ARE COMPARED, THEN
        bge     FDOSUB           ; FRACTS ARE EQUAL: DO SUBTR.
        inca                     ; NEXT BYTE
        ldb     a,x              ; FOR COMPARISON
        bra     WH0345           ; ENDWH
EW0346:
;
;        IF IT FELL OUT OF THE LOOP, THE THE CC REGISTER
;    TELLS THE RESULT OF THE COMPARISON.
;
        blo     FDSHFT           ; UNLESS DIVISOR WAS LARGER
EI0344:                          ; ENDIF  A SUBTRACTION IS REQUIRED
;
;        GENERATE A QUOTIENT BIT OF '1' AND SUBTRACT THE
;    DIVISOR FROM THE DIVIDEND.
;
FDOSUB: equ     *
        lda     RSIND,s          ; GET BYTE INDEX
        ldb     RSBIT,s          ; GET BIT MASK
        orb     a,u              ; OR '1' INTO RESULT
        stb     a,u
;
; XSBTRY SUBTRACT  DIVISOR FROM DIVIDEND
        ldd     7,x
        subd    7,y
        std     7,x
        ldd     5,x
        sbcb    5+1,y
        sbca    5,y
        std     5,x
        ldd     3,x
        sbcb    3+1,y
        sbca    3,y
        std     3,x
        ldd     1,x
        sbcb    1+1,y
        sbca    1,y
        std     1,x
        ldb     0,x
        sbcb    0,y
        stb     0,x
;
;        NOW SHIFT THE DIVIDEND FRACTION TO THE
;    LEFT ONE BIT, SAVING BIT SHIFTED OUT OF THE
;    MSBYTE IN 'VBIT'.  ALSO ADJUST QUOTIENT
;    BIT MASK TO GENERATE THE NEXT BIT.
;
FDSHFT: equ     *
        clra                     ; CLEAR CARRY
; LSHIFT 0,X,9  SHIFT DIVIDEND LEFT
;
;
;  THIS MACRO DOES A LEFT SHIFT ON A MULTI-
; PRECISION OPERAND THAT IS UP TO 10 BYTES
; LONG, WHOSE MOST SIG. BYTE IS POINTED TO
; BY EITHER 0FF,X , OFF,Y , OR OFF,U; WHERE
; "OFF" IS A CONSTANT OFFSET SPECIFIED UPON
; INVOCATION OF THE MACRO. THE CARRY IS SHIFTED
; IN FROM THE LEFT.
;
; TO INVOKE LSHIFT:
;
;     LSHIFT  <"0FF">,< X,Y OR U >,< BYTE LENGTH >
;
; CHECK FOR PROPER NO. OF ARGUMENTS
;
;
; CHECK FOR PROPER POINTER REG.( X OR Y )
;
;
; CHECK NO. OF BYTES ARGUMENT; MUST BE > 0
; AND <= 10.
;
;
;
; START CODE GENERATION
;
        rol     (0)+(9)-1,x
        rol     (0)+(9)-2,x
        rol     (0)+(9)-3,x
        rol     (0)+(9)-4,x
        rol     (0)+(9)-5,x
        rol     (0)+(9)-6,x
        rol     (0)+(9)-7,x
        rol     (0)+(9)-8,x
        rol     (0)+(9)-9,x
;
;
        ldb     #0
        rolb                     ; SAVE CARRY OUT
        stb     VBIT_FMULDV,s
        ror     RSBIT,s          ; ROTATE QUOTIENT BIT MASK
; IFCC CS  UNLESS THIS BYTE NOT FINISHED
        bcc     EI0347
        ror     RSBIT,s          ; ROTATE BIT INTO MSB OF MASK
        inc     RSIND,s          ; AND MOVE TO NEXT QUOTIENT BYTE
EI0347:                          ; ENDIF
        inc     BITCNT_FMULDV,s  ; INCR. COUNT OF BITS GENERATED
        lda     BITCNT_FMULDV,s
        bra     WH0342           ; ENDWH END  LOOP TO GENERATE BINARY QUOTIENT
EW0343:
;
;        ALL SIGNIFICANT BITS ARE GENERATED. NOW SET THE
;    STICKY BYTE TO NON-ZERO IF THE REMAINING PART OF
;    THE DIVIDEND IS NON-ZERO.
;
        leau    -FRACTR,u
        clra
WH0348:
        cmpa    FRCSIZ,s         ; WHILE A,LE,(FRCSIZ,S)
        bgt     EW0349
        tst     a,x              ; IFTST (A,X),NE,0
        beq     EI0350
        lda     #10              ; IF DIVIDEND<>0, SET
        sta     STIKY,u          ; STIKY BYTE AND END LOOP
        bra     EI0351           ; ELSE
EI0350:
        inca
EI0351:                          ; ENDIF
        bra     WH0348           ; ENDWH
EW0349:
;
;    NORMALIZE FRACTION ONE BIT TO LEFT, IF NEEDED.
;
        leax    RESULT,u
        lda     FRACT,x
; IFCC GE  IF MSBIT NOT A ONE
        blt     EI0352
        lbsr    NORM1            ; NORMALIZE RESULT
EI0352:                          ; ENDIF
;
;        FORCE AN UNDERFLOW WHEN ZERO IS GENERATED AS A RESULT,
;    BY DISALLOWING A NORMAL ZERO TO PASS THROUGH.
;
        ldd     EXP,x            ; IF RESULT EXPONENT IS MINIMUM,
        cmpd    #$8000           ; IF D,EQ,#$8000
        bne     EI0353
        lbsr    DNORM1           ; FIX IT SO EXPONENT IS'NT MINIMUM
EI0353:                          ; ENDIF
;
;        CHECK FOR EXCEPTIONS AND ROUND RESULT
;
        lbsr    VALID            ; VALIDATE RESULT
;
;        CLEAN UP STACK AND SPLIT
;
        leas    FDLOCL,s
        rts


;;; FRMSQT.SA
;
;
;    DEFINE EXTERNAL REFERENCES
;
;
;
;
;    REVISION HISTORY:
;      DATE        PROGRAMMER       REASON
;
;    23.MAY.80     G.WALKER         ORIGINAL
;    1.JULY.80     G.WALKER         CODE COMPACTION
;    17.JUL.80     G.WALKER         MORE CODE SHRINK
;                                     AND IOP SUBR.
;    18.JUL.80     G.WALKER         ADD 'SQINCK' BY G.S.
;    07.AUG.80     G. STEVENS       FIX GT TO GE IN SQINCK
;    15.OCT.80     G.WALKER         FIX CALL TO TFRACT IN FSQRT
;    17.DEC.80     G.WALKER         DO FINAL FPADD IN EXTENDED PREC.
;
;***************************************************
;
;    FPREM --
;        THIS ROUTINE CALCULATES THE REMAINDER OF
;    ARG1 / ARG2.  THE OPERATION IS DEFINED BY:
;        RESULT = ARG1 - ARG2*N
;    WHERE N IS THE INTEGER NEAREST ARG1/ARG2 AND
;    N IS EVEN IF ABS(N - ARG1/ARG2) = 1/2. (I.E.
;    IT IS A TIE WHICH WAY TO ROUND)
;
;        THE ACTUAL ALGORITHM USED TO FIND THE REMAINDER
;    INVOLVES CALCULATING ALL THE INTEGER BITS OF
;    THE RESULT IN A 'FUNNY DIVISION' LOOP.  THE
;    DIVIDEND LEFT OVER IS THE RAW REMAINDER, I.E.
;    THE REMAINDER OBTAINED BY TRUNCATION.  THE NUMBER
;    OF INTEGER BITS IN THE RESULT, WHICH IS THE
;    NUMBER OF DIVISION ITERATIONS THAT MUST BE
;    PERFORMED, IS OBTAINED FROM THE DIFFERENCE IN
;    EXPONENTS OF THE TWO ARGUMENTS.
;        THE ACTUAL REMAINDER IS OBTAINED BY SIMULATING
;    A 'ROUND TO NEAREST' OPERATION ON THE QUOTIENT.
;    IF THE RAW REMAINDER IS LESS THAN HALF THE DIVISOR, THE
;    RESULT IS THE RAW REMAINDER.  IF THE RAW REMAINDER IS
;    GREATER THAN HALF THE DIVISOR, THE DIVISOR IS
;    SUBTRACTED ONCE MORE FROM THE RAW REMAINDER TO GIVE THE
;    RESULT.  IF THE RAW REMAINDER IS EQUAL TO HALF THE DIVISOR,
;    THEN THE SUBTRACTION IS PERFORMED ONLY IF THE LAST
;    BIT OF THE QUOTIENT WAS A ONE (WAS ODD).
;
;    LOCAL STORAGE:
;      FRCNDX (0) -- LARGEST INDEX INTO FRACTION
;      VBIT (1)   -- CARRY OUT OF HIGH-ORDER DIVIDEND
;      LSTBIT (2) -- LAST BIT OF INTEGER QUOTIENT GENERATED
;      BITCNT (3) -- 2-BYTE COUNT OF QUOTIENT BITS GENERATED
;
FRCNDX_FRMSQT: equ 0
VBIT_FRMSQT: equ 1
LSTBIT: equ     2
BITCNT_FRMSQT: equ 3
;
;
FREM:   equ     *
        leas    -5,s             ; RESERVE LOCAL STORAGE
        lda     RPREC,u
        lsra
        leax    >FRCTAB,pcr      ; GET LARGEST INDEX TO FRACTION
        ldb     a,x
        decb                     ; CHANGE BYTE COUNT TO INDEX
        stb     FRCNDX_FRMSQT,s
;
;       CREATE COUNT OF INTEGER BITS IN QUOTIENT
;    AS DIFFERENCE OF ARGUMENT EXPONENTS + 1.
;
        ldd     EXP1,u
        subd    EXP2,u
        addd    #1
        std     BITCNT_FRMSQT,s
;
;    CREATE POINTERS TO ARGUMENT FRACTIONS
;
        leax    FRACT1,u
        leay    FRACT2,u
;
;        DIVIDE ARG1 BY ARG2, GENERATING ALL THE INTEGER
;    QUOTIENT BITS (WHICH MAY BE A LARGE NUMBER OF THEM!!).
;    ONLY THE MOST RECENTLY GENERATED BIT IS SAVED.  EACH
;    TIME THE DIVIDEND IS LEFT SHIFTED, ITS EXPONENT IS
;    DECREMENTED BY ONE TO SO THAT THE VALUE OF THE
;    DIVIDEND IS NOT CHANGED BY THE SHIFT.
;
        clr     VBIT_FRMSQT,s    ; NO INITIAL CARRY
        clr     LSTBIT,s         ; INITIALLY CLEAR QUOTIENT
;                       COUNT OF QUOTIENT BITS IS IN D-REG
WH0354:
        cmpd    #0               ; WHILE D,GT,#0  LOOP TO GENERATE QUOTIENT BITS
        ble     EW0355
        tst     VBIT_FRMSQT,s    ; IFTST (VBIT_FRMSQT,S),EQ,#0  IF CARRY OUT IS ZERO
        bne     EI0356
        clra                     ; COMPARE FRACTIONS
        ldb     a,x
WH0357:
        cmpb    a,y              ; WHILE B,EQ,(A,Y)  UNLESS BYTES ARE UNEQUAL
        bne     EW0358
        cmpa    FRCNDX_FRMSQT,s  ; IF ALL BYTES COMPARED, ARE EQUAL
        bge     FRMSUB           ; SO DO SUBTRACT
        inca                     ; NEXT BYTE
        ldb     a,x              ; FOR COMPARISON
        bra     WH0357           ; ENDWH
EW0358:
;
;        IF IT FELL OUT OF THE LOOP, THE THE CC REGISTER
;    TELLS THE RESULT OF THE COMPARISON.
;
        bhi     FRMSUB           ; DIVISOR WAS SMALLER, SO SUBTRACT
        clr     LSTBIT,s         ; ELSE GENERATE 0 QUOTIENT BIT
        bra     FRMSHF           ; AND NO SUBTRACT
EI0356:                          ; ENDIF  CARRY OUT IS EQUAL ZERO
;
;        GENERATE A QUOTIENT BIT OF '1' AND SUBTRACT THE
;    DIVISOR FROM THE DIVIDEND.
;
FRMSUB: equ     *
        lda     #1
        sta     LSTBIT,s         ; GENERATE A 1 AS QUOTIENT BIT
        lbsr    XSUBY            ; SUBTRACT DIVISOR FROM DIVIDEND
;
;        NOW SHIFT THE DIVIDEND FRACTION TO THE
;    LEFT ONE BIT, SAVING BIT SHIFTED OUT OF THE
;    MSBYTE IN 'VBIT'.  ALSO ADJUST QUOTIENT
;    BIT MASK TO GENERATE THE NEXT BIT.
;
FRMSHF: equ     *
        clra                     ; CLEAR CARRY
; LSHIFT 0,X,9  SHIFT DIVIDEND LEFT
;
;
;  THIS MACRO DOES A LEFT SHIFT ON A MULTI-
; PRECISION OPERAND THAT IS UP TO 10 BYTES
; LONG, WHOSE MOST SIG. BYTE IS POINTED TO
; BY EITHER 0FF,X , OFF,Y , OR OFF,U; WHERE
; "OFF" IS A CONSTANT OFFSET SPECIFIED UPON
; INVOCATION OF THE MACRO. THE CARRY IS SHIFTED
; IN FROM THE LEFT.
;
; TO INVOKE LSHIFT:
;
;     LSHIFT  <"0FF">,< X,Y OR U >,< BYTE LENGTH >
;
; CHECK FOR PROPER NO. OF ARGUMENTS
;
;
; CHECK FOR PROPER POINTER REG.( X OR Y )
;
;
; CHECK NO. OF BYTES ARGUMENT; MUST BE > 0
; AND <= 10.
;
;
;
; START CODE GENERATION
;
        rol     (0)+(9)-1,x
        rol     (0)+(9)-2,x
        rol     (0)+(9)-3,x
        rol     (0)+(9)-4,x
        rol     (0)+(9)-5,x
        rol     (0)+(9)-6,x
        rol     (0)+(9)-7,x
        rol     (0)+(9)-8,x
        rol     (0)+(9)-9,x
;
;
        ldb     #0
        rolb                     ; SAVE CARRY OUT
        stb     VBIT_FRMSQT,s
        ldd     EXP1,u           ; DECREMENT EXPONENT TO COMPENSATE
        subd    #1               ; FOR LEFT SHIFT
        std     EXP1,u
        ldd     BITCNT_FRMSQT,s  ; COUNT OF BITS GENERATED
        subd    #1
        std     BITCNT_FRMSQT,s
        bra     WH0354           ; ENDWH END  LOOP TO GENERATE BINARY QUOTIENT
EW0355:
;
;        IF THE OVERFLOW BIT (VBIT) IS SET, THEN
;    SHIFT IT RIGHT INTO ARG1 TO ALLOW COMPARISON
;    BETWEEN ARG1 AND ARG2.
;
        ldb     VBIT_FRMSQT,s
; IFCC NE
        beq     EI0359
        rorb                     ; PUT VBIT IN CARRY
        leax    -FRACT,x         ; POINT TO FRACTION OF ARG1
        lbsr    DNORM1
        leax    FRACT,x          ; POINT TO ALL OF ARG1
EI0359:                          ; ENDIF
;
;        IF THE REMAINDER (NOW IN ARG1) IS LESS
;    THAN HALF THE DIVISOR, THEN IT IS RETURNED
;    UNCHANGED AS THE RESULT.  IF THE REMAINDER
;    IS GREATER THAN HALF THE DIVISOR, THEN
;    THE DIVISOR IS SUBTRACTED FROM IT ONE MORE
;    TIME.  IF THE REMAINDER IS EQUAL TO HALF THE
;    DIVISOR, THEN THE SUBTRACTION IS PERFORMED
;    ONLY IF THE LAST INTEGER BIT IS A 1, I.E.
;    ROUND TO EVEN OF THE QUOTIENT IS SIMULATED.
;
        ldd     EXP-FRACT,y      ; GET EXPONENT OF ARG2
        subd    #1
        cmpd    EXP-FRACT,x      ; IF D,GE,(EXP-FRACT,X)  COMPARE TO EXP OF PARTIAL REM
        blt     EI0360
        bgt     RMNOSB           ; HALF REM GT DIVISOR, SO NO SUBTR.
        clra                     ; ELSE COMPARE FRACTIONS
        ldb     a,x
WH0361:
        cmpb    a,y              ; WHILE B,EQ,(A,Y)
        bne     EW0362
        cmpa    FRCNDX_FRMSQT,s  ; IF A,GE,(FRCNDX_FRMSQT,S)
        blt     EI0363
        tst     LSTBIT,s
        bne     RMSUB            ; ROUND IF REM IS ODD
        bra     RMNOSB           ; DONT ROUND IF EVEN
EI0363:                          ; ENDIF  WE HAVE COMPARED ALL BYTES
        inca
        ldb     a,x
        bra     WH0361           ; ENDWH
EW0362:
;
;    CC REG TELLS RESULT OF COMPARE IF THEY ARE
;    NOT EQUAL.
;
        blo     RMNOSB           ; IF REM IS LESS, DONT SUBTRACT
EI0360:                          ; ENDIF  DIVISOR EXP. IS LESS
;
RMSUB:  equ     *
        lda     SIGN-FRACT,x     ; SET DIVISOR (ARG2) SIGN TO OPPOSITE
        eora    #$80             ; OF DIVIDEND (ARG1) SIGN
        sta     SIGN-FRACT,y
        lda     RPREC,u          ; SAVE CURRENT ROUNDING MODE
        pshs    a
        lda     #EXT             ; SET MODE TO EXTENDED (TO AVOID
        sta     RPREC,u          ; SINGLE OR DOUBLE UNDERFLOW)
        lbsr    FADD             ; SUBTRACT DIVISOR FROM RAW REMAINDER
        puls    a                ; RESTORE OLD ROUNDING MODE
        sta     RPREC,u
        bra     RMEND
;
RMNOSB: equ     *
        leay    RESULT,u         ; MOVE RAW REMAINDER TO RESULT
        leax    ARG1,u
        lbsr    FPMOVE
;
RMEND:  equ     *
;
;    NORMALIZE RESULT, IF NEEDED
;
        leax    RESULT,u
        lbsr    LNORM            ; PERFORM MULTI-BIT NORMALIZE
;
;        CHECK FOR EXCEPTIONS AND ROUND RESULT
;
        lbsr    VALID            ; VALIDATE RESULT
;
;        CLEAN UP STACK AND SPLIT
;
        leas    5,s
        rts
;*************************************************
;
;    FSQRT --
;        CALCULATES SQUARE ROOT OF ARG2 ON THE STACK,
;    LEAVING IT IN THE RESULT.  THE ALGORITHM IS
;    FROM:
;        DAVID M. YOUNG AND R.T. GREGORY.  A SURVEY
;     OF NUMERICAL MATHEMATICS. VOL 1 (READING, MASS.:
;     ADDISON-WESLEY), 1972, PP. 61-62.
;
;    THE ALGORITHM FOR TAKING THE SQUARE ROOT OF THE
;    BINARY FRACTION MAY BE FOUND IN:
;        HANS W. GESCHWIND AND EDWARD J. MCCLUSKEY.
;    DESIGN OF DIGITAL COMPUTERS. (NEW YORK: SPRINGER-
;    VERLAG), 1975, PP. 293-301.
;
;    LOCAL STORAGE:
;        FRCNDX (0) -- LARGEST INDEX TO BYTE IN FRACTION
;        FRBITS (1) -- NO. BITS IN FRACTION OF THIS PRECISION
;        BITCNT (2) -- COUNTER FOR RESULT BITS GENERATED
;        VBIT   (3) -- HIGH-ORDER BIT OF ARG2.
;        RSLBIT (4) -- BIT MASK FOR RESULT BIT TO BE GENERATED
;        RSLNDX (5) -- INDEX OF BYTE FOR NEXT RESULT BIT
;        TSTBIT (6) -- BIT MASK TO CREATE TEST VALUE BIT
;        TSTNDX (7) -- BYTE INDEX WHERE TO CREATE TEST BIT
;
;****
;
FRCNDX_FRMSQT_2: equ 0
FRBITS_FRMSQT: equ 1
BITCNT_FRMSQT_2: equ 2
VBIT_FRMSQT_2: equ 3
RSLBIT: equ     4
RSLNDX: equ     5
TSTBIT: equ     6
TSTNDX: equ     7
;
FSQRT:  equ     *
        tst     ARG2,u           ; IFTST (ARG2,U),NE,#0
        beq     EI0364
; IOP 1  RETURN INVALID OP OF 1
; CHECK FOR ILLEGAL CASES
; NOT ILLEGAL
        lda     #(1)
        lbsr    IOPSUB           ; SET IOP CODE,IOP BIT & RETURN A NAN
        lbra    EI0365           ; ELSE L  ARG NOT NEG, TAKE SQRT
EI0364:
;
;    INITIALIZE LOCAL STORAGE
;
        leas    -8,s
        leax    >FRCTAB,pcr
        lda     RPREC,u
        lsra
        ldb     a,x
        decb
        stb     FRCNDX_FRMSQT_2,s ; INIT. LARGEST BYTE INDEX
        leax    >BITTBL,pcr
        ldb     a,x
        stb     FRBITS_FRMSQT,s  ; INIT. NUMBER OF RESULT BITS
;
;        CALCULATE SQUARE ROOT OF EXPONENT BY MAKING
;    IT EVEN AND THEN DIVIDING IT IN HALF.  IF EXPONENT
;    IS ODD, INCREMENT IT AND DENORMALIZE THE FRACTION
;    ONE BIT TO THE RIGHT SO THAT THE ARGUMENT IS NOT
;    CHANGED IN VALUE.
;
;
        leax    FRACT2,u         ; POINT TO ARGUMENT
        leay    FRACTR,u         ; POINT TO RESULT
;
        ldd     EXP2,u
        asra                     ; DIVIDE EXPONENT BY 2
        rorb
; IFCC CS  IF EXPONENT WAS ODD
        bcc     EI0366
        addd    #1               ; INCR IT SO IS EVEN
        andcc   #$FE             ; SHIFT 0 INTO FRACTION
        lbsr    SHIFTR           ; FROM THE LEFT
EI0366:                          ; ENDIF
        std     EXPR,u           ; SAVE SQRT OF EXPONENT
;
;        LOOP TO CALCULATE THE SQUARE ROOT OF THE
;    FRACTION, GENERATING ONE BIT OF THE RESULT FOR
;    EACH INTERATION.  THE OPERATION IS SIMILAR TO
;    A BINARY DIVISION, EXCEPT THAT THE PARTIAL
;    RESULT IS ITSELF USED AS THE TEST DIVISOR.
;        THE TEST RESULT IS CREATED BY SETTING THE
;    BIT WHICH IS ONE PLACE TO THE RIGHT OF THE
;    BIT ABOUT TO BE GENERATED.  AFTER THE TEST
;    AND SUBTRACTION (IF ANY) IS PERFORMED, THE
;    TEST BIT IS REMOVED AND THE PROPER QUOTIENT
;    BIT IS INSERTED INTO THE RESULT.  THEN THE
;    ARGUMENT IS SHIFTED ONE PLACE TO THE LEFT, AND
;    THE QUOTIENT AND TEST BIT MASKS ARE MOVED ONE
;    BIT TO THE RIGHT.
;        WHEN ALL FRACTION BITS HAVE BEEN GENERATED,
;    THE RESULT IS ROUNDED.
;
        lda     #$80
        sta     RSLBIT,s         ; INIT. RESULT BIT MASK
        lsra
        sta     TSTBIT,s         ; INIT. TEST BIT MASK
        clra
        sta     RSLNDX,s         ; INIT. RESULT BYTE INDEX
        sta     TSTNDX,s         ; INIT. TEST BYTE INDEX
        sta     VBIT_FRMSQT_2,s  ; INIT. OVERFLOW BIT
;
;        ALIGN ARGUMENT FRACTION WITH RESULT
;    RADIX POINT.
;
        clra                     ; CLEAR CARRY BIT
        lbsr    SHIFTR
;
;    NOW LOOP THE LOOP.
;
        clra
        sta     BITCNT_FRMSQT_2,s
WH0367:
        cmpa    FRBITS_FRMSQT,s  ; WHILE A,LE,(FRBITS_FRMSQT,S)
        bgt     EW0368
        lda     TSTNDX,s
        ldb     TSTBIT,s
        orb     a,y              ; CREATE TEST VALUE
        stb     a,y
;
;        COMPARE TEST VALUE TO ARGUMENT.  IF TEST
;    IS SMALLER OR EQUAL,  SUBTRACT THE TEST VALUE
;    FROM THE ARGUMENT AND GENERATE A 1 BIT IN
;    THE RESULT.  OTHERWISE GENERATE A 0 BIT IN
;    THE RESULT.
;
        tst     VBIT_FRMSQT_2,s  ; VBIT=1 MEANS ARGUMENT LARGER
        bne     FSQSUB           ; SO DO SUBTRACTION
;
        clra
        ldb     a,y              ; FIRST BYTE OF RESULT
WH0369:
        cmpb    a,x              ; WHILE B,EQ,(A,X)
        bne     EW0370
        cmpa    FRCNDX_FRMSQT_2,s ; IF DIVIDEND EQUALS TEST VALUE
        bge     FSQSUB           ; DO SUBTRACTION
        inca
        ldb     a,y
        bra     WH0369           ; ENDWH
EW0370:
;
;        IF CONTROL FELL OUT OF THE LOOP, THEN
;    ARGUMENT IS NOT EQUAL TO RESULT AND THE
;    CC REGISTER TELLS THE COMPARISON.
;
        blo     FSQSUB           ; SUBTRACT IF RESULT IS SMALLER
;
        bra     FSQSHF           ; AND GO DO SHIFT TO LEFT
;
;
FSQSUB: equ     *
        lbsr    XSUBY            ; SUBTRACT TEST FROM 'DIVIDEND'
;
        ldb     RSLNDX,s
        lda     RSLBIT,s
        ora     b,y              ; INSERT 1 AS RESULT BIT
        sta     b,y
;
;        SHIFT ARGUMENT LEFT BY ONE BIT AND
;    AJDUST MASKS FOR THE TEST AND RESULT BITS.
;
FSQSHF: equ     *
        lda     TSTBIT,s
        ldb     TSTNDX,s         ; REMOVE TEST BIT
        coma
        anda    b,y
        sta     b,y
        clra                     ; CLEAR CARRY BIT
; LSHIFT 0,X,9  SHIFT ARG LEFT
;
;
;  THIS MACRO DOES A LEFT SHIFT ON A MULTI-
; PRECISION OPERAND THAT IS UP TO 10 BYTES
; LONG, WHOSE MOST SIG. BYTE IS POINTED TO
; BY EITHER 0FF,X , OFF,Y , OR OFF,U; WHERE
; "OFF" IS A CONSTANT OFFSET SPECIFIED UPON
; INVOCATION OF THE MACRO. THE CARRY IS SHIFTED
; IN FROM THE LEFT.
;
; TO INVOKE LSHIFT:
;
;     LSHIFT  <"0FF">,< X,Y OR U >,< BYTE LENGTH >
;
; CHECK FOR PROPER NO. OF ARGUMENTS
;
;
; CHECK FOR PROPER POINTER REG.( X OR Y )
;
;
; CHECK NO. OF BYTES ARGUMENT; MUST BE > 0
; AND <= 10.
;
;
;
; START CODE GENERATION
;
        rol     (0)+(9)-1,x
        rol     (0)+(9)-2,x
        rol     (0)+(9)-3,x
        rol     (0)+(9)-4,x
        rol     (0)+(9)-5,x
        rol     (0)+(9)-6,x
        rol     (0)+(9)-7,x
        rol     (0)+(9)-8,x
        rol     (0)+(9)-9,x
;
;
        ldb     #0
        rorb
        stb     VBIT_FRMSQT_2,s  ; SAVE HIGH-ORDER BIT
;
        clra                     ; CLEAR CARRY
        ror     RSLBIT,s         ; MOVE TO NEXT QUOTIENT BIT
; IFCC CS
        bcc     EI0371
        ror     RSLBIT,s
        inc     RSLNDX,s         ; MOVE TO NEXT QUO BYTE
EI0371:                          ; ENDIF
        clra                     ; CLEAR CARRY
        ror     TSTBIT,s         ; MOVE TO NEXT TEST BIT
; IFCC CS
        bcc     EI0372
        ror     TSTBIT,s         ; MOVE TO NEXT TEST BYTE
        inc     TSTNDX,s
EI0372:                          ; ENDIF
        inc     BITCNT_FRMSQT_2,s
        lda     BITCNT_FRMSQT_2,s
        bra     WH0367           ; ENDWH LOOP  TO GENERATE RESULT BITS
EW0368:
;
;        SET STICKY BYTE NONZERO IF ARGUMENT
;    IS STILL NON ZERO.
;
        ldb     FRCNDX_FRMSQT_2,s
        incb
        leax    -FRACT,x         ; POINT TO ENTIRE INPUT ARGUMENT
        lbsr    TFRACT           ; TEST ARG FRACTION FOR ZERO
; IFCC NE  AND SET STICKY <> 0 IF THERE
        beq     EI0373
        inc     STIKY,u          ; ARE ANY ONE BITS LEFT IN ARGUMENT
EI0373:                          ; ENDIF
        leas    8,s              ; REMOVE LOCAL STORAGE
;
;        NORMALIZE RESULT LEFT ONE BIT IF NEEDED.
;
        leax    RESULT,u
        lda     FRACT,x
; IFCC GE  IF MSB NOT SET
        blt     EI0374
        lbsr    NORM1            ; NORM. RESULT
EI0374:                          ; ENDIF
;
;
        lbsr    ROUND            ; ROUND TO APPROPRIATE PREC.
;
EI0365:                          ; ENDIF  END CALCULATE FOR POS NUMBERS
;
        rts
;
;********************************************************
;
;    SQINCK --
;        CHECKS INFINTIES AGAINST THE AFFINE AND
;    PROJECTIVE CLOSURE MODES WHEN PERFORMING A SQUARE
;    ROOT OPERATION.
;
;    ON ENTRY:
;        U -- STAK FRAME POINTER.
;
;    ON EXIT:
;        RESULT ON STACK FRAME CONTAINS EITHER ARG2 OR
;            A NAN.
;        U UNCHANGED.
;        CC, D, X, Y ARE DESTROYED.
;
SQINCK: equ     *
        lda     [PFPCB,u]        ; CHECK INFINITY CLOSURE MODE
        anda    #CTLAFF
;
;        IF PROJECTIVE MODE THEN SIGNAL IOP=1 AND RETURN
;    A NAN.
;
; IFCC EQ
        bne     EI0375
; IOP 1
; CHECK FOR ILLEGAL CASES
; NOT ILLEGAL
        lda     #(1)
        lbsr    IOPSUB           ; SET IOP CODE,IOP BIT & RETURN A NAN
;
;        ELSE IN AFFINE MODE, IF ARG2 IS +INFINITY
;    RETURN ARG2.
;
        bra     EI0376           ; ELSE
EI0375:
        lda     SIGN2,u
; IFCC GE  IF IT IS +
        blt     EI0377
        lbsr    RTAR2            ; RETURN ARG2
;
;        ELSE IN AFFINE MODE, IF ARG2 IS -INF. SIGNAL
;    IOP=1 AND RETURN A NAN.
;
        bra     EI0378           ; ELSE
EI0377:
; IOP 1
; CHECK FOR ILLEGAL CASES
; NOT ILLEGAL
        lda     #(1)
        lbsr    IOPSUB           ; SET IOP CODE,IOP BIT & RETURN A NAN
EI0378:                          ; ENDIF
EI0376:                          ; ENDIF
;
        rts
;


;;; INS.SA
;
;    DEFINE  EXTERNAL REFERENCES
;
;
;
;
;    REVISION HISTORY:
;      DATE       PROGRAMMER         REASON
;
;    23.MAY.80    G.WALKER &         ORIGINAL
;    17.JUN.80    G. STEVENS         FIX DECBIN
;    05.AUG.80    G. STEVENS         FIX DECBIN( S FOR U TYPO )
;    28.AUG.80    J. BONEY           CLEAR INEXACT BEFORE LAST ROUND
;    28.AUG.80    G. STEVENS         CHECK FOR ZERO FRACTION STRING
;    24.OCT.80    G. STEVENS         FIX UP BCD MINUS SIGN PROBLEM
;    15.DEC.80    G. STEVENS         SET STIKY PROPERLY FOR FINAL ROUND
;
;
;
; LOCAL EQUATES
;
DMINUS_INS: equ $0F              ; BCD STRING MINUS SIGN
DPLUS_INS: equ  00               ; BCD STRING PLUS SIGN
;
;***********************************************************
;
; PROCEDURE  STRBIN
;
;    STRBIN CONVERTS A SIGNED UNPACKED BCD STRING
; REPRESENTING A FLOATING PT. SIGNIFICAND AND CONVERTS
; IT TO A BINARY FLOATING PT. NO. IN INTERNAL FORMAT.
;
; ON ENTRY: X - POINTS TO THE INTERNAL STACK LOCATION
;               OF THE RESULTING FLOATING VALUE.
;
;           Y - POINTS TO THE START OF THE BCD STRING
;
;
;
; REGISTERS EQUATES
;
;
STRBIN: equ     *
;
; CONVERT FRACTION STRING TO A BINARY INTEGER
;
        leax    FRACT,x
;
        lbsr    STRINT
;
        leax    -FRACT,x
;
; SET THE SIGN OF THE RESULT TO THE SIGN OF THE
; BCD STRING.
;
;
        lda     -1,y             ; SIGN OF THE BCD STRING
        cmpa    #DMINUS_INS      ; IF A,EQ,#DMINUS_INS  SIGN NEGATIVE
        bne     EI0379
        lda     #$80
        sta     SIGN,x
;
EI0379:                          ; ENDIF
;
; SET EXPONENT TO FRACTSIZE-1
;
        ldd     #FRACSZ-9
        std     EXP,x
;
; NORMALIZE SIGNIFICAND
;
        lbsr    LNORM
;
;
        rts                      ; RETURN
;
;
;***********************************************************
;
; PROCEDURE  DECBIN
;
;       DECBIN CONVERTS A FLOATING PT. NO. THAT IS
; REPRESENTED BY AN UNPACKED BCD STRING INTO ITS
; INTERNAL BINARY REPRESENTATION. THE BCD STRING
; HAS THE FOLLOWING FORM:
;
; +-------------------+---+-----------------+---+
; | 19 DIGIT FRACT.   |SF | 4 DIGIT EXP.    |SE |
; +-------------------+---+-----------------+---+
;
;  SF = SIGN FRACTION ; 0 = PLUS, -1 = MINUS
;  SE = SIGN EXPONENT ;   SAME
;
; LOCAL STORAGE ON THE STACK
;
BDEXP:  equ     0                ; BINARY DECIMAL EXPONENT
TCTL:   equ     BDEXP+2          ; TEMP LOC. OF CTL. BYTE
TRND:   equ     TCTL+1           ; TEMP LOC. OF ROUNDING PREC.
;
;
DECBIN: equ     *
;
; CHECK FOR A ZERO FRACTION IF SO RETURN A TRUE ZERO
;
        ldy     FRACT2,u
        leay    DECSIG,y         ; POINT AT THE DECIMAL EXPONENT
        clra
        ldb     a,y              ; GET FIRST DIGIT
        andb    #$0F             ; MASK OFF UPPER NIBBLE
WH0380:
        cmpb    #0               ; WHILE B,EQ,#0
        bne     EW0381
        inca
        ldb     a,y
        andb    #$0F
        cmpa    #SIGDIG          ; IF A,GE,#SIGDIG
        blt     EI0382
        ldb     #$FF
;
EI0382:                          ; ENDIF
;
        bra     WH0380           ; ENDWH
EW0381:
        cmpa    #SIGDIG          ; IF A,GE,#SIGDIG  FRACTIONS ALL ZEROS
        blt     EI0383
        lbsr    RTZERO           ; RETURN A TRUE ZERO
;
        lbra    EXITIN           ; EXIT ROUTINE
;
EI0383:                          ; ENDIF
;
        leas    -(TRND+1),s      ; CREATE SPACE FOR LOCALS
;
; CONVERT BCD EXPONENT STRING TO A BINARY INTEGER
; RESULT TO RESIDE IN EXP2
;
        ldy     FRACT2,u
        leay    DECEXP,y         ; POINT Y AT THE BCD EXPONENT
        leax    BDEXP,s          ; POINT TO THE LOC. OF THE BCD EXP.
        ldb     #EXPDIG          ; NO. OF BCD DIGITS IN EXP
        lda     #EXPLEN          ; NO. OF BYTES IN BIN. DEC. EXP.
;
        lbsr    STRINT           ; BCD STRING TO BIN. INTEGER
;
; CHECK THE SIGN OF THE EXPONENT; IF NEGATIVE
; COMPLEMENT THE RESULT OF STRINT
;
        ldy     FRACT2,u
        lda     SE,y
        cmpa    #DMINUS_INS      ; IF A,EQ,#DMINUS_INS  EXPONENT NEGATIVE
        bne     EI0384
        com     BDEXP,s
        neg     BDEXP+1,s
; IFCC CC
        bcs     EI0385
        inc     BDEXP,s
;
EI0385:                          ; ENDIF
;
EI0384:                          ; ENDIF
;
; CONVERT BCD FRACTION TO AN INTEGER VALUED FLOATING VALUE
;
        leay    DECSIG,y         ; POINT TO  SIGN OF BCD FRACTION
        leax    RESULT,u         ; POINT TO THE LOC. OF F.P. RESULT
        ldb     #SIGDIG          ; NO. OF BCD DIGITS IN FRACTION
        lda     #SIGLEN-1        ; NO. OF BYTES IN THE FRACTION
;
        bsr     STRBIN           ; BCD STRING TO FLOATING INTEGER
;
; NOW MASSAGE THE FLOATING INTEGER SO THAT THE INFLUENCE
; OF THE BASE 10 EXPONENT( BDEXP ) IS TAKEN INTO ACCOUNT
; THIS IS DONE BY REPEATED MULTIPLICATIONS OR DIVISIONS
; BY 10 USING THE BASE 10 EXPONENT AS A COUNTER FOR THIS
; PROCCESS. THE BASE 10 EXPONENT MUST FIRST BE ADJUSTED
; BY A FACTOR OF P TO TAKE INTO ACCOUNT THE LOCATION OF
; DECIMAL IN THE ORIGINAL BCD FRACTION STRING. SINCE P
; IS JUST THE LOCATION OF THE PT. FROM THE LEAST SIG.
; END OF THE STRING, THEN ALL ONE DOES IS SUBTRACT P
; FROM THE BASE 10 EXPONENT.
;
; ADJUSTS EXPONENT; SUBTRACT P FROM BDEXP
;
        clr     TPARAM,u
        ldd     TPARAM,u         ; VALIDATE P
; IFCC LT  P NEGATIVE
        bge     EI0386
        bra     INVLD            ; GO TO INVALID
;
EI0386:                          ; ENDIF
        cmpd    #MAXP            ; IF D,GT,#MAXP  IF P TOO BIG
        ble     EI0387
;
INVLD:  equ     *
;
        lda     #7               ; SIGNAL INVALID OPERATION = 7
        lbsr    IOPSET
        ldd     #MAXP            ; DEFAULT TO P = MAX
        std     TPARAM,u
;
EI0387:                          ; ENDIF
        ldd     BDEXP,s          ; GET DECIMAL EXPONENT
        subd    TPARAM,u         ; SUBTRACT P
        std     BDEXP,s          ; RESTORE DECIMAL EXPONENT
;
; PERFORM THE OPERATIONS IN EXTENDED PRECISION
; WITH ROUND TO NERAEST IN EFFECT.
;
        lda     [PFPCB,u]        ; GET CONTROL BYTE
        sta     TCTL,s           ; SAVE IT
        anda    #$FF-(CTLRND+CTLSIZ)
        ora     #PREXT+RN
        sta     [PFPCB,u]        ; RESET CONTROL BYTE
;
        lda     RPREC,u          ; GET CURRENT ROUNDING PRECISION
        sta     TRND,s           ; SAVE IT
        lda     #EXT             ; REPLACE WITH EXTENDED
        sta     RPREC,u
;
; SAVE THE FLOATING INTEGER,I , ON THE S STACK
;
        leas    -ARGSIZ,s        ; CREAT SPACE
        leax    RESULT,u         ; SOURCE
        leay    0,s              ; DESTINATION
        lbsr    FPMOVE           ; MOVE I TO TEMP
;
; CALCULATE 10^[(W-P)] AND PLACE IT IN ARG2
;
        ldd     BDEXP+ARGSIZ,s   ; GET BASE TEN EXPONENT
; IFCC LT  BASE TEN EXPONENT NEGATIVE
        bge     EI0388
        coma
        comb
        addd    #01
;
EI0388:                          ; ENDIF
;
        lbsr    PWRTEN
;
        leay    ARG2,u           ; DESTINATION
        lbsr    FPMOVE           ; MOVE  10^[(W-P)]
;
; MOVE I BACK TO ARG1 AND DEOENDING ON THE SIGN OF THE
; BASE TEN EXPONENT EITHER MULTIPLY IT BY 10^(W-P)
; ( EXP. POSITIVE ) OR DIVIDE BY 10~(W-P) (EXP. NEGATIVE )
;
        leax    0,s              ; SOURCE
        leay    ARG1,u           ; DESTINATION
        lbsr    FPMOVE           ; MOVE I TO ARG1
;
        leas    ARGSIZ,s         ; REMOVE TEMP I FROM STACK
;
; ZERO OUT THE STACK FRAME RESULT
;
        leax    RESULT,u
        ldb     #CLRALL          ; CLEAR ALL OF THE ARGUMENT
        lbsr    CLRES
;
        ldd     BDEXP,s          ; CHECK SIGN BASE TEN EXP.
; IFCC GE  BASE TEN EXPONENT POSITIVE
        blt     EI0389
        lbsr    FMUL             ; MULTIPLY I * 10^(W-P)
;
        bra     EI0390           ; ELSE BASE  TEN EXPONENT NEGATIVE
EI0389:
        lbsr    FDIV             ; DIVIDE I / 10~(W-P)
;
EI0390:                          ; ENDIF
;
;
; RESTORE ORIGINAL CONTROL BYTE
;
        ldd     TCTL,s           ; ORIGINAL CTL. BYTE AND PREC.
        sta     [PFPCB,u]        ; RESTORE CONTROL BYTE
        stb     RPREC,u          ; RESTORE ROUNDING PRECISION
;
; CLEAR THE INEXACT BIT FROM ANY PREVIOUS OPERATIONS
; THE FINAL ROUND OR THE CHECK FOR VALID RESULT
; WILL HAVE FINAL SAY ON INEXACT.
;
        lda     TPARAM,u
        anda    #$FF-ERRINX      ; CLEAR INEXACT BIT
        sta     TPARAM,u
;
; SET UP THE FINAL ROUND
;
        leax    RESULT,u         ; POINTER TO THE ARGUMENT
        clr     STIKY,u          ; CLEAR STICKY FROM PREVIOUS ROUND
        clrb                     ; NO SHIFTING IN DENORM
;
        lbsr    DENORM           ; SET STIKY
;
; NOW ROUND THE RESULT TO THE DESIRED PRECISION AS
; PER CALLERS ROUNDING MODE AND PRECISION
;
        lbsr    ROUND
;
;
; CHECK FOR OVERFLOW AND UNDERFLOW AND TAKE APPROPRIATE
; ACTION DEPENDING WHETHER TRAPS ARE ENABLED OR NOT.
;
        lbsr    CHKUNF           ; CHECK FOR UNDERFLOW
; IFCC EQ
        bne     EI0391
;
; IF TRAPS ENABLED THEN RETURN A "NAN" ELSE INVOKE
; UNFL_NO_TRAP
;
        ldy     PFPCB,u          ; POINT AT CONTROL BLOCK
        lda     ENB,y
        anda    #ENBUNF          ; UNDEFLOW TRAP ENABLE FLAG
; IFCC NE  TRAP ENABLED
        beq     EI0392
        lbsr    RTNAN            ; RETURN A "NAN"
;
        bra     EI0393           ; ELSE TRAP  DISABLED
EI0392:
        lbsr    UNFLNT           ; NO TRAP HANDLER
;
EI0393:                          ; ENDIF  TRAPS ENABLED
;
EI0391:                          ; ENDIF  UNDERFLOW CHECK
;
; CKECK FOR OVERFLOW
;
        lbsr    CHKOVF
; IFCC EQ
        bne     EI0394
;
; IF TRAPS ENABLED THEN RETURN A "NAN" ELSE INVOKE
; OVFL_NO_TRAP
;
        ldy     PFPCB,u          ; LOOK AT CONTROL BLOCK
        lda     ENB,u
        anda    #ENBOVF          ; OVERFLOW TRAP ENABLE FLAG
; IFCC NE  TRAP ENABLED
        beq     EI0395
        lbsr    RTNAN            ; RETURN A "NAN"
;
        bra     EI0396           ; ELSE TRAP  DISABLED
EI0395:
        lbsr    OVFLNT           ; NO TRAP HANDLER
;
EI0396:                          ; ENDIF  TRAP ENABLED
;
EI0394:                          ; ENDIF  OVERFLOW CHECK
;
EXTINS: equ     *                ; EXIT POINT FOR INS
;
        leas    (TRND+1),s       ; CLEAN UP LOCCALS FROM STACK
;
;
EXITIN: equ     *                ; DECBIN EXIT POINT
;
;
        rts                      ; RETURN
;
;    LOCAL EQUATES
;
EXPLEN: equ     2
SIGLEN: equ     9
ACCLEN: equ     SIGLEN-1
;
;
;
;
;
;********************************************************
;
; PROCEDURE  STRINT
;
;     STRINT CONVERTS AN UNSIGNED DECIMAL VALUE( RE-
; PRESENTED BY AN ARRAY OF UNPACKED BCD DIGITS) TO
; AN UNSIGNED BINARY INTEGER .
;
; ON ENTRY: Y - POINTS TO THE START OF THE BCD ARRAY
;
;           X - POINTS TO THE START OF THE ACCUMULATOR
;               FOR THE BINARY RESULT.
;
;           A - CONTAINS THE LENGTH OF THE BINARY RESULT
;               ( IN BYTES )
;
;           B - CONTAINS THE NUMBER OF BYTES IN THE BCD ARRAY
;
; ON EXIT: THE BINARY ACCUMULATOR POINTED TO BY X CONTAINS
;          THE BINARY INTEGER EQUIVALENT TO THE BCD STRING.
;
;          X, Y, A, B - UNCHANGED
;
; LOCAL STORAGE ON THE STACK
;
;             0,S - BYTE LENGTH OF THE BINARY RESULT
;             1,S - BYTE LENGTH OF THE BCD ARRAY
;             2,S - POINTER TO THE BINARY RESULT
;             4,S - POINTER TO THE BCD ARRAY
;
;
;
;
STRINT: equ     *
;
        pshs    x,y,a,b          ; SAVE CALLERS REGISTERS
;
; ZERO OUT THE BINARY ACCUMULATOR
;
WH0397:
        cmpa    #0               ; WHILE A,GT,#0
        ble     EW0398
        deca
        clr     a,x
;
        bra     WH0397           ; ENDWH
EW0398:
;
; SKIP OVER THE LEADING ZEROS IN THE BCD ARRAY
;
        clra
        ldb     a,y
WH0399:
        cmpb    #0               ; WHILE B,EQ,#0
        bne     EW0400
        inca
        ldb     a,y
        cmpa    1,s              ; IF A,EQ,(1,S)  BYTE INDEX = MAX INDEX
        bne     EI0401
        ldb     #-1              ; TERMINATE LOOP
;
EI0401:                          ; ENDIF
;
        bra     WH0399           ; ENDWH
EW0400:
;
; CONVERT REMAINING BCD DIGITS TO BINARY INTEGER
;
;
;
WH0402:
        cmpa    1,s              ; WHILE A,LT,(1,S),L  CONVERT BCD ARRAY
        lbge    EW0403
;
; SAVE BYTE INDEX INTO BCD ARRAY
;
        pshs    a
;
;
; MULTIPLY BINARY ACCUMULATOR BY 10
;
        ldb     1,s              ; BINARY ACCUMULATOR LENGTH
        cmpb    #EXPLEN          ; IF B,EQ,#EXPLEN  EXPONENT CONVERSION
        bne     EI0404
; MUL10 X,EXPLEN
;***************************************************
;
;   MUL10
;
;     MUL10 TAKES A MULTI- PRECISION BINARY INTEGER
; AND MULTIPLIES IT BY 10. THIS OPERATION IS USEFULL
; FOR PERFORMING DECIMAL TO BINARY CONVERSIONS. UPON
; INVOCATION REG. X MUST POINT TO THE MSBYTE OF THE
; MULTI-BYTE ARGUMENT.
;
; ON ENTRY: X - POINTS TO THE MSBYTE OF THE INPUT
;           OPERAND.
;
; ON EXIT: THE INPUT ARGUMENT IS MULTIPLIED BY 10
;
;          X IS UNCHANGED; A & B DESTROYED
;
;   TO INVOKE MUL10:
;
;           MUL10      X,< BYTE LENGTH OF OPERAND >
;
; CHECK FOR PROPER NO. OF ARGUMENTS
;
;
; CREATE A TEMPORARY A TEMPORARY ACCUMULATOR ON THE STACK
;
        leas    -EXPLEN,s
;
; MULTIPLY INPUT BY 2 I.E. LEFT SHIFT ONCE
;
        andcc   #NC              ; CLEAR CARRY
; LSHIFT 0,X,(EXPLEN)  LEFT SHIFT
;
;
;  THIS MACRO DOES A LEFT SHIFT ON A MULTI-
; PRECISION OPERAND THAT IS UP TO 10 BYTES
; LONG, WHOSE MOST SIG. BYTE IS POINTED TO
; BY EITHER 0FF,X , OFF,Y , OR OFF,U; WHERE
; "OFF" IS A CONSTANT OFFSET SPECIFIED UPON
; INVOCATION OF THE MACRO. THE CARRY IS SHIFTED
; IN FROM THE LEFT.
;
; TO INVOKE LSHIFT:
;
;     LSHIFT  <"0FF">,< X,Y OR U >,< BYTE LENGTH >
;
; CHECK FOR PROPER NO. OF ARGUMENTS
;
;
; CHECK FOR PROPER POINTER REG.( X OR Y )
;
;
; CHECK NO. OF BYTES ARGUMENT; MUST BE > 0
; AND <= 10.
;
;
;
; START CODE GENERATION
;
        rol     (0)+((EXPLEN))-1,x
        rol     (0)+((EXPLEN))-2,x
;
;
;
; COPY ARG*2 TO A TEMPORARY ACCUMULATOR
;
        ldb     #(EXPLEN)        ; ARGUMENT SIZE
WH0405:
        cmpb    #0               ; WHILE B,GT,#0
        ble     EW0406
        decb
        lda     b,x              ; SOURCE
        sta     b,s              ; DESTINATION
;
        bra     WH0405           ; ENDWH
EW0406:
;
; LEFT SHIFT ARGUMENT TWICE MORE TO YIELD 8*
; INPUT ARGUMENT.
;
        ldb     #2
WH0407:
        cmpb    #0               ; WHILE B,GT,#0
        ble     EW0408
        andcc   #NC              ; CLEAR CARRY
; LSHIFT 0,X,(EXPLEN)  LEFT SHIFT
;
;
;  THIS MACRO DOES A LEFT SHIFT ON A MULTI-
; PRECISION OPERAND THAT IS UP TO 10 BYTES
; LONG, WHOSE MOST SIG. BYTE IS POINTED TO
; BY EITHER 0FF,X , OFF,Y , OR OFF,U; WHERE
; "OFF" IS A CONSTANT OFFSET SPECIFIED UPON
; INVOCATION OF THE MACRO. THE CARRY IS SHIFTED
; IN FROM THE LEFT.
;
; TO INVOKE LSHIFT:
;
;     LSHIFT  <"0FF">,< X,Y OR U >,< BYTE LENGTH >
;
; CHECK FOR PROPER NO. OF ARGUMENTS
;
;
; CHECK FOR PROPER POINTER REG.( X OR Y )
;
;
; CHECK NO. OF BYTES ARGUMENT; MUST BE > 0
; AND <= 10.
;
;
;
; START CODE GENERATION
;
        rol     (0)+((EXPLEN))-1,x
        rol     (0)+((EXPLEN))-2,x
;
;
        decb                     ; DECREMENT COUNTER
;
        bra     WH0407           ; ENDWH
EW0408:
;
; NOW ADD 8*INPUT TO 2*INPUT TO YIELD 10*INPUT
;
        ldb     #(EXPLEN)        ; ARGUMENT LENGTH
        decb                     ; CONVERT LENGTH TO OFFSET
;
        clra
WH0409:
        cmpb    #0               ; WHILE B,GE,#0
        blt     EW0410
        rora                     ; RESTORE CARRY
        lda     b,x              ; GET ARG1
        adca    b,s              ; ADD IN ARG2
        sta     b,x              ; SAVE RESULT
        rola                     ; SAVE CARRY IN A
        decb                     ; DECREMENT INDEX
;
        bra     WH0409           ; ENDWH
EW0410:
;
        leas    EXPLEN,s         ; CLEAN UP STACK
;
;
;
        bra     EI0411           ; ELSE SIGNIFICAND  CONVERSION
EI0404:
; MUL10 X,ACCLEN
;***************************************************
;
;   MUL10
;
;     MUL10 TAKES A MULTI- PRECISION BINARY INTEGER
; AND MULTIPLIES IT BY 10. THIS OPERATION IS USEFULL
; FOR PERFORMING DECIMAL TO BINARY CONVERSIONS. UPON
; INVOCATION REG. X MUST POINT TO THE MSBYTE OF THE
; MULTI-BYTE ARGUMENT.
;
; ON ENTRY: X - POINTS TO THE MSBYTE OF THE INPUT
;           OPERAND.
;
; ON EXIT: THE INPUT ARGUMENT IS MULTIPLIED BY 10
;
;          X IS UNCHANGED; A & B DESTROYED
;
;   TO INVOKE MUL10:
;
;           MUL10      X,< BYTE LENGTH OF OPERAND >
;
; CHECK FOR PROPER NO. OF ARGUMENTS
;
;
; CREATE A TEMPORARY A TEMPORARY ACCUMULATOR ON THE STACK
;
        leas    -ACCLEN,s
;
; MULTIPLY INPUT BY 2 I.E. LEFT SHIFT ONCE
;
        andcc   #NC              ; CLEAR CARRY
; LSHIFT 0,X,(ACCLEN)  LEFT SHIFT
;
;
;  THIS MACRO DOES A LEFT SHIFT ON A MULTI-
; PRECISION OPERAND THAT IS UP TO 10 BYTES
; LONG, WHOSE MOST SIG. BYTE IS POINTED TO
; BY EITHER 0FF,X , OFF,Y , OR OFF,U; WHERE
; "OFF" IS A CONSTANT OFFSET SPECIFIED UPON
; INVOCATION OF THE MACRO. THE CARRY IS SHIFTED
; IN FROM THE LEFT.
;
; TO INVOKE LSHIFT:
;
;     LSHIFT  <"0FF">,< X,Y OR U >,< BYTE LENGTH >
;
; CHECK FOR PROPER NO. OF ARGUMENTS
;
;
; CHECK FOR PROPER POINTER REG.( X OR Y )
;
;
; CHECK NO. OF BYTES ARGUMENT; MUST BE > 0
; AND <= 10.
;
;
;
; START CODE GENERATION
;
        rol     (0)+((ACCLEN))-1,x
        rol     (0)+((ACCLEN))-2,x
        rol     (0)+((ACCLEN))-3,x
        rol     (0)+((ACCLEN))-4,x
        rol     (0)+((ACCLEN))-5,x
        rol     (0)+((ACCLEN))-6,x
        rol     (0)+((ACCLEN))-7,x
        rol     (0)+((ACCLEN))-8,x
;
;
;
; COPY ARG*2 TO A TEMPORARY ACCUMULATOR
;
        ldb     #(ACCLEN)        ; ARGUMENT SIZE
WH0412:
        cmpb    #0               ; WHILE B,GT,#0
        ble     EW0413
        decb
        lda     b,x              ; SOURCE
        sta     b,s              ; DESTINATION
;
        bra     WH0412           ; ENDWH
EW0413:
;
; LEFT SHIFT ARGUMENT TWICE MORE TO YIELD 8*
; INPUT ARGUMENT.
;
        ldb     #2
WH0414:
        cmpb    #0               ; WHILE B,GT,#0
        ble     EW0415
        andcc   #NC              ; CLEAR CARRY
; LSHIFT 0,X,(ACCLEN)  LEFT SHIFT
;
;
;  THIS MACRO DOES A LEFT SHIFT ON A MULTI-
; PRECISION OPERAND THAT IS UP TO 10 BYTES
; LONG, WHOSE MOST SIG. BYTE IS POINTED TO
; BY EITHER 0FF,X , OFF,Y , OR OFF,U; WHERE
; "OFF" IS A CONSTANT OFFSET SPECIFIED UPON
; INVOCATION OF THE MACRO. THE CARRY IS SHIFTED
; IN FROM THE LEFT.
;
; TO INVOKE LSHIFT:
;
;     LSHIFT  <"0FF">,< X,Y OR U >,< BYTE LENGTH >
;
; CHECK FOR PROPER NO. OF ARGUMENTS
;
;
; CHECK FOR PROPER POINTER REG.( X OR Y )
;
;
; CHECK NO. OF BYTES ARGUMENT; MUST BE > 0
; AND <= 10.
;
;
;
; START CODE GENERATION
;
        rol     (0)+((ACCLEN))-1,x
        rol     (0)+((ACCLEN))-2,x
        rol     (0)+((ACCLEN))-3,x
        rol     (0)+((ACCLEN))-4,x
        rol     (0)+((ACCLEN))-5,x
        rol     (0)+((ACCLEN))-6,x
        rol     (0)+((ACCLEN))-7,x
        rol     (0)+((ACCLEN))-8,x
;
;
        decb                     ; DECREMENT COUNTER
;
        bra     WH0414           ; ENDWH
EW0415:
;
; NOW ADD 8*INPUT TO 2*INPUT TO YIELD 10*INPUT
;
        ldb     #(ACCLEN)        ; ARGUMENT LENGTH
        decb                     ; CONVERT LENGTH TO OFFSET
;
        clra
WH0416:
        cmpb    #0               ; WHILE B,GE,#0
        blt     EW0417
        rora                     ; RESTORE CARRY
        lda     b,x              ; GET ARG1
        adca    b,s              ; ADD IN ARG2
        sta     b,x              ; SAVE RESULT
        rola                     ; SAVE CARRY IN A
        decb                     ; DECREMENT INDEX
;
        bra     WH0416           ; ENDWH
EW0417:
;
        leas    ACCLEN,s         ; CLEAN UP STACK
;
;
;
EI0411:                          ; ENDIF
;
; ADD IN NEXT BCD DIGIT TO BINARY ACCUMULATOR
;
        lda     0,s              ; BCD BYTE INDEX
        lda     a,y              ; GET NEXT BCD DIGIT
        anda    #$0F             ; MASK OFF UPPER NIBBLE
        ldb     1,s              ; BIN. ACC. LENGTH
        decb                     ; OFFSET TO LSBYTE OF BIN ACC
        adda    b,x
        sta     b,x
;
; PROPAGATE CARRY TO HIGHER ORDER BYTES
;
        anda    #00              ; CLEAR A, SAVE CCR
        rola                     ; SAVE CARRY
        decb
WH0418:
        cmpb    #0               ; WHILE B,GE,#0  PROPAGATE CARRY
        blt     EW0419
        tsta                     ; IFTST A,NE,#0
        beq     EI0420
        adda    b,x              ; ADD IN CARRY
        sta     b,x
        anda    #00              ; CLEAR A, SAVE CCR
        rola                     ; SAVE CARRY
        decb
;
        bra     EI0421           ; ELSE
EI0420:
        ldb     #-1              ; TERMINATE LOOP
;
EI0421:                          ; ENDIF
;
        bra     WH0418           ; ENDWH
EW0419:
;
; INCREMENT BYTE INDEX
;
        puls    a
        inca
;
        lbra    WH0402           ; ENDWH CONVERT  BCD ARRAY
EW0403:
;
;
RET_INS:puls    x,y,a,b,pc       ; RESTORE AND RETURN
;
;


;;; UTILIO.SA
;
;
;    DEFINE EXTERNAL REFERENCES
;
;
;
;    REVISION HISTORY:
;    DATE         PROGRAMMER              REASON
;
;   23.MAY.80     G.WALKER & G.STEVENS    ORIGINAL
;   05.JUN.80     G. STEVENS              FIX LOG2X
;   11.JUN.80     G. STEVENS              FIX PWR TO ACCEPT "0"
;                                         AS AN ARGUMENT.
;   14.JUL.80     G. STEVENS              CODE COMPACTION IN LOG2X
;   17.JUL.80     G. WALKER               CODE SHRINK (XDEF ONE)
;   29.JUL.80     G. WALKER               PWR CLEARS RESULT FOR FMUL
;   31.JUL.80     G. STEVENS              FIX LOG2X FOR ZERO FRACTION
;   03.AUG.80     G. STEVENS              FIX SIDE EFFECTS IN LOG10X
;   27.OCT.80     G. STEVENS              FIX LOG2X SO X-REG. IS SAVED
;   28.OCT.80     G. STEVENS              CHANGE LOG10(2) CONSTANT
;   15.DEC.80     G.WALKER                CLEAR STIKY IN PWRMUL
;
;*********************************************************
;
;        BELOW IS A TABLE CONTAINING FLOATING POINT POWERS
;    OF 10^N FOR N= 1 - 27,54,108,216.  IF THIS TABLE IS
;    TOO LARGE, THE POWERS OF 1 - 27 CAN BE REPLACED BY
;    A MULTIPLY-BY-TEN LOOP.{
;
;
TEN216:
; FPNUM 0,02,CD,B9,A7,4A,06,37,CE,2E,E1,00,00
        fcb     $0,$02,$CD,$B9,$A7,$4A,$06,$37,$CE,$2E,$E1,$00,$00
TEN108:
; FPNUM 0,01,66,DA,01,EE,64,1A,70,8D,EA,00,00
        fcb     $0,$01,$66,$DA,$01,$EE,$64,$1A,$70,$8D,$EA,$00,$00
TEN54:
; FPNUM 0,00,B3,A7,0C,3C,40,A6,4E,6C,52,00,00
        fcb     $0,$00,$B3,$A7,$0C,$3C,$40,$A6,$4E,$6C,$52,$00,$00
TENTAB:
; FPNUM 0,00,03,A0,00,00,00,00,00,00,00,00,00
        fcb     $0,$00,$03,$A0,$00,$00,$00,$00,$00,$00,$00,$00,$00
; FPNUM 0,00,06,C8,00,00,00,00,00,00,00,00,00
        fcb     $0,$00,$06,$C8,$00,$00,$00,$00,$00,$00,$00,$00,$00
; FPNUM 0,00,09,FA,00,00,00,00,00,00,00,00,00
        fcb     $0,$00,$09,$FA,$00,$00,$00,$00,$00,$00,$00,$00,$00
; FPNUM 0,00,0D,9C,40,00,00,00,00,00,00,00,00
        fcb     $0,$00,$0D,$9C,$40,$00,$00,$00,$00,$00,$00,$00,$00
; FPNUM 0,00,10,C3,50,00,00,00,00,00,00,00,00
        fcb     $0,$00,$10,$C3,$50,$00,$00,$00,$00,$00,$00,$00,$00
; FPNUM 0,00,13,F4,24,00,00,00,00,00,00,00,00
        fcb     $0,$00,$13,$F4,$24,$00,$00,$00,$00,$00,$00,$00,$00
; FPNUM 0,00,17,98,96,80,00,00,00,00,00,00,00
        fcb     $0,$00,$17,$98,$96,$80,$00,$00,$00,$00,$00,$00,$00
; FPNUM 0,00,1A,BE,BC,20,00,00,00,00,00,00,00
        fcb     $0,$00,$1A,$BE,$BC,$20,$00,$00,$00,$00,$00,$00,$00
; FPNUM 0,00,1D,EE,6B,28,00,00,00,00,00,00,00
        fcb     $0,$00,$1D,$EE,$6B,$28,$00,$00,$00,$00,$00,$00,$00
; FPNUM 0,00,21,95,02,F9,00,00,00,00,00,00,00
        fcb     $0,$00,$21,$95,$02,$F9,$00,$00,$00,$00,$00,$00,$00
; FPNUM 0,00,24,BA,43,B7,40,00,00,00,00,00,00
        fcb     $0,$00,$24,$BA,$43,$B7,$40,$00,$00,$00,$00,$00,$00
; FPNUM 0,00,27,E8,D4,A5,10,00,00,00,00,00,00
        fcb     $0,$00,$27,$E8,$D4,$A5,$10,$00,$00,$00,$00,$00,$00
; FPNUM 0,00,2B,91,84,E7,2A,00,00,00,00,00,00
        fcb     $0,$00,$2B,$91,$84,$E7,$2A,$00,$00,$00,$00,$00,$00
; FPNUM 0,00,2E,B5,E6,20,F4,80,00,00,00,00,00
        fcb     $0,$00,$2E,$B5,$E6,$20,$F4,$80,$00,$00,$00,$00,$00
; FPNUM 0,00,31,E3,5F,A9,31,A0,00,00,00,00,00
        fcb     $0,$00,$31,$E3,$5F,$A9,$31,$A0,$00,$00,$00,$00,$00
; FPNUM 0,00,35,8E,1B,C9,BF,04,00,00,00,00,00
        fcb     $0,$00,$35,$8E,$1B,$C9,$BF,$04,$00,$00,$00,$00,$00
; FPNUM 0,00,38,B1,A2,BC,2E,C5,00,00,00,00,00
        fcb     $0,$00,$38,$B1,$A2,$BC,$2E,$C5,$00,$00,$00,$00,$00
; FPNUM 0,00,3B,DE,0B,6B,3A,76,40,00,00,00,00
        fcb     $0,$00,$3B,$DE,$0B,$6B,$3A,$76,$40,$00,$00,$00,$00
; FPNUM 0,00,3F,8A,C7,23,04,89,E8,00,00,00,00
        fcb     $0,$00,$3F,$8A,$C7,$23,$04,$89,$E8,$00,$00,$00,$00
; FPNUM 0,00,42,AD,78,EB,C5,AC,62,00,00,00,00
        fcb     $0,$00,$42,$AD,$78,$EB,$C5,$AC,$62,$00,$00,$00,$00
; FPNUM 0,00,45,D8,D7,26,B7,17,7A,80,00,00,00
        fcb     $0,$00,$45,$D8,$D7,$26,$B7,$17,$7A,$80,$00,$00,$00
; FPNUM 0,00,49,87,86,78,32,6E,AC,90,00,00,00
        fcb     $0,$00,$49,$87,$86,$78,$32,$6E,$AC,$90,$00,$00,$00
; FPNUM 0,00,4C,A9,68,16,3F,0A,57,B4,00,00,00
        fcb     $0,$00,$4C,$A9,$68,$16,$3F,$0A,$57,$B4,$00,$00,$00
; FPNUM 0,00,4F,D3,C2,1B,CE,CC,ED,A1,00,00,00
        fcb     $0,$00,$4F,$D3,$C2,$1B,$CE,$CC,$ED,$A1,$00,$00,$00
; FPNUM 0,00,53,84,59,51,61,40,14,84,A0,00,00
        fcb     $0,$00,$53,$84,$59,$51,$61,$40,$14,$84,$A0,$00,$00
; FPNUM 0,00,56,A5,6F,A5,B9,90,19,A5,C8,00,00
        fcb     $0,$00,$56,$A5,$6F,$A5,$B9,$90,$19,$A5,$C8,$00,$00
TEN27:
; FPNUM 0,00,59,CE,CB,8F,27,F4,20,0F,3A,00,00
        fcb     $0,$00,$59,$CE,$CB,$8F,$27,$F4,$20,$0F,$3A,$00,$00
;*************************************************
;
;    PWRTEN --
;        LEAVES AT 'RESULT,U' THE POWER OF TEN
;    SPECIFIED AS A POSITIVE INTEGER IN DREG.
;    PWRTEN USES THE GENERAL 'FMUL' ROUTINE, AND
;    THUS BASHES  ARG1,ARG2, AND RESULT ON THE
;    STACK FRAME.
;
;    ON ENTRY:
;        D = POSITIVE INTEGER POWER OF TEN (1<=D<=512)
;        OTHER REGS DON'T CARE.
;    ON EXIT:
;        ALL REGISTERS ARE UNCHANGED.
;        RESULT,U = FLOATING-POINT POWER OF TEN
;        ARG1 AND ARG2 DESTROYED.
;
;    LOCAL STORAGE:
;        INITN -- 0=RESULT NOT INIT.; 1=IS INIT.
;
INITN:  equ     0
;
;
PWRTEN: equ     *
        pshs    d,cc,x,y,u
        leas    -1,s
        clr     INITN,s
        cmpd    #0               ; IF D,EQ,#0  IF POWER IS ZERO
        bne     EI0422
        leax    >ONE,pcr         ; RETURN 10^0 = ONE
        leay    RESULT,u
        lbsr    FPMOVE           ; MOVE ONE TO THE RESULT
;
        bra     EI0423           ; ELSE
EI0422:
WH0424:
        cmpd    #216             ; WHILE D,GE,#216  WHILE POWER IS 216 OR MORE
        blt     EW0425
        leax    TEN216,pcr       ; MULTIPLY IN 10^216
        subd    #216
        bsr     PWRMUL
        bra     WH0424           ; ENDWH
EW0425:
        cmpd    #108             ; IF D,GE,#108  IF POWER IS 108 OR MORE
        blt     EI0426
        leax    TEN108,pcr       ; MULTIPLY IN 10^108
        subd    #108
        bsr     PWRMUL
EI0426:                          ; ENDIF
        cmpd    #54              ; IF D,GE,#54  IF POWER IS 54 OR MORE
        blt     EI0427
        leax    TEN54,pcr        ; MULTIPLY IN 10^54
        subd    #54
        bsr     PWRMUL
EI0427:                          ; ENDIF
        cmpd    #27              ; IF D,GE,#27  IF POWER IS 27 OR MORE
        blt     EI0428
        leax    TEN27,pcr        ; MULTIPLY IN 10^27
        subd    #27
        bsr     PWRMUL
EI0428:                          ; ENDIF
        cmpd    #0               ; IF D,GT,#0  IF POWER IS STILL NON-ZERO
        ble     EI0429
        decb                     ; CALCULATE ADDRESS OF TABLE
        lda     #13              ; POWER OF TEN
        mul
        leax    TENTAB,pcr
        leax    d,x
        bsr     PWRMUL           ; MULTIPLY IN VALUE FROM TABLE
EI0429:                          ; ENDIF
;
EI0423:                          ; ENDIF
        leas    1,s
        puls    d,cc,x,y,u,pc
;
;****************************************************
;
;    PWRMUL --
;        USED BY 'PWRTEN' TO MULTIPLY THE RESULT BY
;    EACH NEW POWER OF TEN.  IF THE RESULT IS NOT
;    INITIALIZED,  THEN THE APPROPRIATE POWER OF TEN
;    IS MOVED FROM THE TABLE TO THE RESULT,  ELSE
;    THE RESULT IS MULTIPLIED BY THE APPORPRIATE TABLE
;    ENTRY.
;
;    ON ENTRY:
;        X = APPROPRIATE POWER OF TEN IN TABLE
;        OTHER REGS DON'T CARE.
;
;    ON EXIT:
;        D,U,S ARE UNCHANGED.
;        OTHER REGS ARE BASHED.
;
PWRMUL: equ     *
        tst     INITN+2,s        ; IFTST (INITN+2,S),EQ,#0  IF RESULT IS NOT INITIALIZED
        bne     EI0430
        leay    RESULT,u         ; MOVE TABLE VALUE TO RESULT
        lbsr    FPMOVE
        com     INITN+2,s        ; SHOW RESULT AS INITIALIZED
        bra     EI0431           ; ELSE
EI0430:
        leay    ARG1,u           ; ELSE MULTIPLY RESULT BY TABLE
        lbsr    FPMOVE           ; VALUE
        leax    RESULT,u
        leay    ARG2,u
        lbsr    FPMOVE
        pshs    d
        ldb     #CLRFRC          ; CLEAR RESULT FRACTION
        lbsr    CLRES
        clr     STIKY,u          ; ZERO STICKY BYTE INTO FMUL
        lbsr    FMUL             ; MULTILPY POWERS OF TEN
        puls    d
EI0431:                          ; ENDIF
;
        rts
;
;
; HERE IS A FLOATING ONE CONSTANT. NOTE THIS CONSTANT EXISTS
;   IN 'OUTS.SA' AND PERHAPS OTHER MODULES AS WELL.
;   IT IS 'XDEF'ED HERE AND SHOULD BE XREF'ED IN
;   THE OTHER MODULES TO AVOID DUPLICATE CODE.
;
ONE:    fcb     00,00,00,$80,00,00
        fcb     00,00,00,00,00,00
        fcb     TYNORM
;
;******************************************************
;
;    HERE IS THE FUNCTION LOG 10 (X) WHICH IS
; USED WITH THE INS AND OUT ROUTINES TO THE
; FLOATING PT. PACKAGE.
;
;
; PROCEDURE  LOG2X
;
;    LOG2X CHANGES A FLOATING OPERAND, F , TO ITS
; LOGARITHM TO THE BASE 2 BY THE METHOD IN YOUNG AND
; GREGORY, A SURVEY OF NUMERICAL MATHEMATICS,VOL. 1,
; PP. 64-65
;
;  ON ENTRY: X - POINTS TO THE OPERAND IN THE STACK FRAME
;
;  ON EXIT: X - POINTS TO THE LOG2X OF THE INPUT OPERAND
;           ON THE STACK FRAME.
;
;
SINBND: equ     05
DBLBND: equ     07
;
;
LOG2X:  equ     *
;
        pshs    x,y,d            ; SAVE CALLER'S REGISTERS
;
        ldb     RPREC,u          ; GET PRECISION INDEX
;
; SHIFT FRACTION TO THE LEFT ONCE TO YIELD FRACTIONAL
; PART
;
        andcc   #NC              ; CLEAR CARRY
; LSHIFT FRACT,X,7
;
;
;  THIS MACRO DOES A LEFT SHIFT ON A MULTI-
; PRECISION OPERAND THAT IS UP TO 10 BYTES
; LONG, WHOSE MOST SIG. BYTE IS POINTED TO
; BY EITHER 0FF,X , OFF,Y , OR OFF,U; WHERE
; "OFF" IS A CONSTANT OFFSET SPECIFIED UPON
; INVOCATION OF THE MACRO. THE CARRY IS SHIFTED
; IN FROM THE LEFT.
;
; TO INVOKE LSHIFT:
;
;     LSHIFT  <"0FF">,< X,Y OR U >,< BYTE LENGTH >
;
; CHECK FOR PROPER NO. OF ARGUMENTS
;
;
; CHECK FOR PROPER POINTER REG.( X OR Y )
;
;
; CHECK NO. OF BYTES ARGUMENT; MUST BE > 0
; AND <= 10.
;
;
;
; START CODE GENERATION
;
        rol     (FRACT)+(7)-1,x
        rol     (FRACT)+(7)-2,x
        rol     (FRACT)+(7)-3,x
        rol     (FRACT)+(7)-4,x
        rol     (FRACT)+(7)-5,x
        rol     (FRACT)+(7)-6,x
        rol     (FRACT)+(7)-7,x
;
;
;
; NOW SET THE SIGN OF THE LOG2X RESULT TO THE SIGN
; OF THE EXPONENT SINCE THE EXPONENT IS ALMOST THE
; CORRECT VALUE ALREADY
;
        lda     EXP,x
        anda    #BIT7            ; SIGN BIT
        sta     SIGN,x
;
; CONVERT EXPONENT FROM  BINARY INTEGER TO A SIGN
; AND MAGNITUDE FLOATING INTEGER
;
; IFCC LT  EXPONENT NEGATIVE
        bge     EI0432
;
; TAKE 2'S COMPLEMENT OF THE EXPONENT
;
        com     EXP,x
        com     EXP+1,x
;
; SINCE EXPONENT IS NEGATIVE, SET UP A 2'S COMPLEMENT
; ADD BETWEEN THE EXPONENT AND THE FRACTIONAL PART OF
; THE SIGNIFICAND. I.E. -E.0 + 0.FFF = -(E.0 - 1 +
; (1 - 0.FFF)) UNLESS THE FRACTION IS ZERO IN WHICH
; CASE NOTHING IS DONE.
;
; CHECK FOR FRACTION = ZERO
;
        lbsr    TFRACT
; IFCC EQ  FRACTION = ZERO
        bne     EI0433
        ldd     EXP,x            ; CORRECT FCOMPLEMENT
        addd    #01
        std     EXP,x
;
;
; CALCULATE (1 - 0.FFF) WHICH IS REALLY THE 2'S COMP.
; OF (0.FFF)
;
        bra     EI0434           ; ELSE
EI0433:
        leax    FRACT,x
        ldb     #COMPSZ          ; NO OF BYTES
        lbsr    COMP2
        leax    -FRACT,x         ; RESTORE X-REG
;
EI0434:                          ; ENDIF  FRACTION = ZERO
;
EI0432:                          ; ENDIF  EXPONENT NEGATIVE
;
; COMBINE THE EXPONENT AND FRACTION INTO ONE FLOATING
; VALUE I.E. JUST SHIFT THE EXPONENT INTO THE SIGNIFICAND
; AND SET THE CORRECT RESULTING EXPONENT.
;
        ldb     RPREC,u          ; PRECISION INDEX
        cmpb    #SIN             ; IF B,EQ,#SIN  SINGLE PRECISION
        bne     EI0435
        leay    SINBND,x         ; BYTE BOUNDARY SINGLE PREC.
;
        bra     EI0436           ; ELSE DOUBLE  PRECISION
EI0435:
        leay    DBLBND,x         ; BYTE BOUNDARY DOUBLE PREC.
;
        lda     DBLBND+2,x       ; LSBYTE FRACTION
        sta     DBLBND+4,x
;
EI0436:                          ; ENDIF  SINGLE PRECISION
;
; MOVE REST OF SIGNIFICAND OVER 2 BYTES
;
        pshs    x
WH0437:
        cmpy    ,s++             ; WHILE Y,GE,(,S++)
        blt     EW0438
; MOVD (0,Y),(2,Y)
        ldd     0,y
        std     2,y
        leay    -2,y
        pshs    x
;
        bra     WH0437           ; ENDWH
EW0438:
;
; SET CORRECT EXPONENT I.E. EXPSIZ -1 = 15
;
        ldd     #EXPSIZ-1
        std     EXP,x
;
; NOW NORMALIZE THE RESULTING FLOATING VALUE
;
        lbsr    LNORM
;
        puls    x,y,d,pc         ; RESTORE AND RETURN
;*****************************************************
;
; PROCEDURE LOG10X
;
;    LOG10X COMPUTES THE LOG TO THE BASE 10 OF
; A FLOATING OPERAND, F. THE LOG10(X) IS CALC-
; ULATED AS DESCRIBED IN THE "SPECIFICATION"
; BY JEROME COONEN BY USING THE RELATION:
;
;   LOG10(X) = LOG2(X) * LOG10(2)
;
; ON ENTRY: X - POINTS TO THE ARGUMENT ON THE
;           STACK FRAME.
;
; ON EXIT: RESULT,U CONTAINS LOG10(X) OF THE
;         INPUT ARGUMENT
;
; LOCAL EQUATE
COMPSZ: equ     08
;
LOG10X: equ     *
;
        pshs    x,y,d            ; SAVE CALLERS REGS.
;
        bsr     LOG2X            ; FIND LOG2(X)
;
; CHECK FOR A ZERO RESULT FROM LOG2(X), IF SO THEN
; THEN RETURN A ZERO AND TERMINATE CALCULATIONS.
;
        lbsr    TFRACT           ; TEST FOR ZERO
; IFCC EQ
        bne     EI0439
        ldd     #$8000
        std     EXP,x            ; SET ZERO EXPONENT
        clr     SIGN,x           ; MAKE RESULT POSITIVE
        lda     #TYZERO
        sta     TYPE,x           ; SET TYPE FOR ZERO
;
; ELSE CONTINUE AS PLANNED
;
        lbra    EI0440           ; ELSE L
EI0439:
;
; TEMPORARILY PERFORM ALL CALCULATIONS IN EXTENDED
;
        lda     RPREC,u          ; PRECISION INDEX
        pshs    a                ; SAVE IT
        lda     #EXT             ; EXTENDED PRECISION INDEX
        sta     RPREC,u          ; REPLACE INDEX
;
; NOW FIND OUT WHERE TO PUT THE LOG10(2) CONSTANT;
; THIS DEPENDS ON WHERE LOG2(X) IS. NEXT MOVE THE
; CONSTANT INTO THE STACK FRAME.
;
        leay    ARG1,u           ; TRY ARG1
        pshs    y
        cmpx    ,s++             ; IF X,EQ,(,S++)  IF ALREADY TAKEN
        bne     EI0441
        leay    ARG2,u           ; USE ARG2
;
EI0441:                          ; ENDIF
;
;
        leax    >LOG102,pcr      ; LOG10(2) CONSTANT
        lbsr    FPMOVE           ; BRING IT IN
;
; TEMPORARILY CHANGE THE ROUND MODE TO NEAREST;
; FCMULT ROUNDS ITS RESULT AT THE END OF THE OPERATION
;
        lda     [PFPCB,u]        ; PRESENT CTRL. BYTE
        pshs    a                ; SAVE IT
;
        anda    #$FF-(BIT1+BIT2) ; REMOVE RND. MODE
        ora     #RN              ; REPLACE WITH NEAREST
        sta     [PFPCB,u]        ; REPLACE CTRL. BYTE
;
; PERFORM MULTIPLICATION: LOG2(X) * LOG10(2)
;  = LOG10(X)
;
        leax    RESULT,u         ; ZERO OUT RESULT
        ldb     #CLRALL
        lbsr    CLRES
;
        lbsr    FMUL
;
; RESTORE OID ROUNDING MODE IN THE CONTROL BYTE OF
; THE FPCB
;
        puls    d                ; OLD CTRL. BYTE
        sta     [PFPCB,u]        ; RESTORE IT
;
; RESTORE PPREC PRECISION INDEX
;
        stb     RPREC,u          ; REPLACE IT
;
; FINALLY MOVE  LOG10X  BACK TO THE LOCATION
; OF THE ORIGINAL INPUT ARGUMENT.
;
        leax    RESULT,u         ; SOURCE
        ldy     2,s              ; POINTER TO ORIGINAL ARGUMENT
        lbsr    FPMOVE           ; MOVE IT!
;
;
EI0440:                          ; ENDIF  LOG2X EQUALS ZERO
;
        puls    x,y,d,pc         ; RESTORE AND RETURN
;
;
; HERE IS THE LOG10(2) CONSTANT
;
LOG102: fcb     00,$FF,$FE,$9A,$20,$9A
        fcb     $84,$FB,$CF,$F7,$99,00
        fcb     TYNORM
;


;;; FADS.SA
;
;
; LINKNG LOADER DEFINITIONS
;
;
;
;
;    REVISION HISTORY:
;      DATE          PROGRAMMER               REASON
;
;    23.MAY.80       G.WALKER                 ORIGINAL
;    16.JUN.80       G. STEVENS               FIX FSUB
;     1.JUL.80       G.WALKER                 CODE COMPACTION
;    13.JUL.80       G.WALKER                 SPEED & SHRINK
;    17.JUL.80       G.WALKER                 REWRITE TO CORRECT
;                                               HANDLING OF UN-NORM.
;    22.JUL.80       G.WALKER                 INCLUDE STICKY IN COMPL.
;    06.AUG.80       G.WALKER                 OR BITS OF RESULT INTO
;                                               STICKY BYTE
;    13.AUG.80       G.WALKER                 SAVE BYTES USING "DENORM"
;    18.AUG.80       G. STEVENS               SAVE MORE BYTES W/ "DENORM"
;    07.OCT.80       G.WALKER                 CORRECT LARGER ARG MOVE
;
;*************************************************
;
;    FADD --
;        ADDS TWO ARGUMENTS FROM THE STACK FRAME
;    AND LEAVES THE RESULT IN THE STACK FRAME. THE
;    EXPONENT OF THE RESULT IS THE LARGEST OF THE
;    TWO EXPONENTS.  THE ARGUMENT WITH THE SMALLER
;    EXPONENT IS DENORMALIZED UNTIL THE TWO EXPONENTS
;    ARE EQUAL.  BITS SHIFTED OUT TO THE RIGHT ARE OR'ED
;    INTO THE STICKY BYTE.
;        IF THE DIFFERENCE IN EXPONENTS EXCEEDS ROUNDING
;    PRECISION + GUARD BIT, THEN RESULT IS ARGUMENT
;    WITH THE LARGEST EXPONENT,  ELSE THE ARGUMENT WITH
;    THE SMALLEST FRACTION IS COMPLEMENTED AND THE TWO
;    FRACTIONS ARE ADDED.  THE RESULT IS TESTED FOR ZERO
;    DUE TO CANCELLATION AND NORMALIZED IF ONE OF THE
;    INPUT ARGUMENTS WAS NORMALIZED.
;
;    ALGORITHM IS:
;
;    IF EXP1 > EXP2 THEN
;        EXPR=EXP1; SMALLER=ARG2;
;    ELSE
;        EXPR=EXP2; SMALLER=ARG1;
;    ENDIF
;    GET ABSOLUTE DIFFERENCE IN EXPONENTS;
;    IF DIFFERENCE > PRECISION THEN
;       RETURN LARGER ARGUMENT;
;    ELSE
;      DENORMALIZE SMALLER, THROWING BITS TO THE RIGHT
;        INTO THE STICKY BUCKET;
;      REMEMBER IF ONE ARGUMENT IS NOW NORMALIZED;
;      IF SIGN1 <> SIGN2 THEN
;        IF FRACT1 < FRACT2 THEN
;          2'S COMPL. FRACT1;  SIGNR=SIGN2
;        ELSE
;          2'S COMPL. FRACT2; SIGNR=SIGN1
;        ENDIF
;      ENDIF   SIGNS ARE NOT EQUAL
;      ADD THE FRACTIONS INTO THE RESULT
;    ENDIF
;
;    IF THE V-BIT IS SET THEN
;       SHIFT RESULT FRACTION RIGHT ONE BIT AND INCREMENT
;       RESULT EXPONENT;
;    ENDIF
;    IF FRACTR = 0 THEN
;      IF ONE ARGUMENT WAS NORMALIZED
;        RETURN SIGNED NORMAL ZERO
;      ELSE
;        RETURN SIGNED UN-NORMALIZED ZERO
;      ENDIF
;    ELSE        FRACTR <> 0
;      IF ONE ARGUMENT WAS NORMALIZED
;        NORMALIZE RESULT
;      ENDIF
;    ENDIF
;    CHECK FOR UNDERFLOW;
;    ROUND RESULT TO PROPER PRECISION;
;    CHECK FOR OVERFLOW.
;
;**
;
;    LOCAL STORAGE USED:  (STACK DISPLACEMENT)
;       FRCNDX (1) -- LARGEST INDEX OF BYTES IN FRACT.
;       FRBITS (2) -- TWO BYTE COUNT OF SIGNIFICANT BITS +
;                    GUARD BIT IN THE FRACTION
;       EXPDIF (2) -- (2 BYTES) DIFFERENCE IN EXPONENTS
;       ADUNRM (1) -- MSBIT IS 0 IF BOTH ARGUMENTS WERE
;                     UNNORMALIZED AFTER DENORMALIZATION
;                     OF SMALLER ARGUMENT
;       TMPX   (2) -- TEMP. SAVE FOR X-REGISTER
;       DIDCMP (1) -- =0 IF NO COMPLEMENT, =1 IF A COMPLEMENT
;                     WAS PERFORMED.
;
;
FRCNDX_FADS: equ 0
FRBITS_FADS: equ 1
EXPDIF: equ     3
ADUNRM: equ     5
TMPX_FADS: equ  6
DIDCMP: equ     8
;
;
FADD:   equ     *
        leas    -9,s             ; RESERVE LOCAL STORAGE
        lda     RPREC,u
        lsra
        leax    >FRCTAB,pcr
        ldb     a,x              ; GET # BYTES FOR THIS PRECISION
        decb                     ; CHANGE TO LARGEST INDEX
        stb     FRCNDX_FADS,s
        leax    >BITTBL,pcr
        ldb     a,x
        sex                      ; EXTEND TO 16 BIT
        std     FRBITS_FADS,s    ; SAVE # OF FRACTION BITS
        clr     DIDCMP,s         ; DEFAULT TO NO COMPL.
;
;    FIND WHICH ARGUMENT IS SMALLER
;
        ldx     EXP1,u
        cmpx    EXP2,u           ; IF X,GT,(EXP2,U)
        ble     EI0442
        leax    ARG1,u           ; X POINTS TO ARG WITH LARGER EXP
        leay    ARG2,u           ; Y POINTS TO ARG WITH SMALLR EXP
        bra     EI0443           ; ELSE
EI0442:
        leax    ARG2,u           ; X POINTS TO ARG WITH LARGER  EXP
        leay    ARG1,u           ; Y POINTS TO ARG WITH SMALLER EXP
EI0443:                          ; ENDIF
;
;        CREATE ABSOLUTE DIFFERENCE IN EXPONENTS.
;
        ldd     EXP,x            ; SUBTRACT SMALLER EXP FROM LARGER
        subd    EXP,y
        std     EXPDIF,s         ; SAVE DIFFERENCE IN EXPS
        leax    FRACT,x          ; POINT TO FRACTION PART
        leay    FRACT,y
;
;        IF THE DIFFERENCE IN EXPONENTS IS LARGER THAN THE
;   NUMBER OF SIGNIFICANT BITS IN THIS PRECISION, THEN
;   'OR' THE  FRACTION OF THE SMALLER ARGUMENT INTO
;   THE STIKY BYTE AND MOVE LARGER FRACTION TO THE RESULT.
;
        cmpd    FRBITS_FADS,s    ; IF D,GT,(FRBITS_FADS,S)  UNLESS FRACTIONS OVERLAP
        ble     EI0444
        lda     0,x              ; TEST NORMALIZATION OF LARGER ARG
        anda    #$80             ; (SMALLER IS DENORMED)
        sta     ADUNRM,s
        lda     FRCNDX_FADS,s
        clrb                     ; INITIAL STICKY BYTE IS ZERO
WH0445:
        cmpa    #0               ; WHILE A,GE,#0
        blt     EW0446
        orb     a,y              ; 'OR' SMALLER FRACTION
        deca                     ; INTO STICKY BYTE
        bra     WH0445           ; ENDWH
EW0446:
        stb     STIKY,u          ; SAVE NEW STIKY BYTE
        leax    -FRACT,x         ; POINT TO ENTIRE FP NUMBER FOR MOVE
;                     LARGER ARG WILL BE COPIED TO RSLT
        lbra    EI0447           ; ELSE L  SMALLER FRACTION OVERLAPS
EI0444:
;
;       ELSE DENORMALIZE SMALLER AND SHIFT ONE BITS
;    OUT OF THE RIGHT INTO THE STICKY BYTE.
;
        pshs    x                ; SAVE XREG
        leax    -FRACT,y         ; POINT TO SMALLER NUMBER
        lbsr    DENORM           ; DENORM IT BASE ON COUNT IN 'B'
        puls    x                ; RESTORE X-REG
;
;        TEST NORMALIZATION OF FRACTIONS: 'ADUNRM'
;    IS =1 IF ONE WAS NORMALIZED, =0 IF BOTH UNNORM-
;    ALIZED.
;
        lda     0,x
        ora     0,y              ; STORE WHETHER EITHER FRACTION
        anda    #$80             ; MASK TO MSBIT
        sta     ADUNRM,s         ; IS NORMALIZED
;
;     IF ARGS DIFFER IN SIGN, THEN COMPLEMENT
;  THE SMALLER ARG'S FRACTION
;
        lda     ARG1,u
        cmpa    ARG2,u           ; IF A,NE,(ARG2,U)  UNLESS SIGNS THE SAM
        beq     EI0448
;
;        COMPARE SIZES OF FRACTIONS.
;
        lda     #1
        sta     DIDCMP,s         ; SAVE THAT COMPLEMENT WAS DONE
        stx     TMPX_FADS,s      ; TEMP. SAVE X-REG FOR COMPL.
        clra                     ; BYTE INDEX
        ldb     a,x
WH0449:
        cmpb    a,y              ; WHILE B,EQ,(A,Y)  LOOP TO COMPARE BYTES
        bne     EW0450
        cmpa    FRCNDX_FADS,s    ; IF ALL BYTES ARE COMPARED,
        bge     FADSMY           ; THEN FRACTS ARE EQUAL
        inca
        ldb     a,x
        bra     WH0449           ; ENDWH
EW0450:
;        IF BYTES NOT EQUAL, THEN BRANCH ON CC-REG.
        bhi     FADSMY           ; Y POINTS TO SMALLER FRACT
;
FADSMX: equ     *                ; FRACT,X IS SMALLER
        lda     -FRACT,y         ; GET SIGN OF LARGER FRACT IN A
        sta     -FRACT,x         ; RESULT SIGN INTO ARG WITH LARGER EXP
;                           (WILL ULTIMATELY BE MOVED TO RESULT)
        bra     DOCMPL           ; COMPLEMENT FRACT POINTED TO BY X-REG
;
;        NOW COMPLEMENT THE SMALLER FRACTION.
;
FADSMY: equ     *                ; Y-POINTS TO SMALLER FRACTION
        leax    0,y              ; POINT X TO SMALLER FRACTION
;
DOCMPL: equ     *
        ldb     FRCNDX_FADS,s    ; B CONTAINS LARGEST INDEX INTO FRACTION
        cmpx    TMPX_FADS,s      ; IF X,EQ,(TMPX_FADS,S)  IF FRACTION TO BE COMPLEMENTED
        bne     EI0451
        lbsr    COMP2            ; WAS NOT DENORMALIZED--2'S COMPL.
        bra     EI0452           ; ELSE ELSE  STIKY BYTE IS PART OF FRACTION
EI0451:
        tst     STIKY,u          ; IFTST (STIKY,U),EQ,#0  IF ZERO STIKY, DO 2'S COMP
        bne     EI0453
        lbsr    COMP2
        bra     EI0454           ; ELSE ELSE  DO 1'S COMP.
EI0453:
WH0455:
        cmpb    #0               ; WHILE B,GE,#0
        blt     EW0456
        com     b,x
        decb
        bra     WH0455           ; ENDWH
EW0456:
EI0454:                          ; ENDIF  TEST ON STIKY = 0
EI0452:                          ; ENDIF  COMPLEMENT DENORMALIZED FRACTION
        ldx     TMPX_FADS,s      ; RESTORE POINTER TO ARG WITH SMLR EXP
EI0448:                          ; ENDIF  SIGNS ARE NOT THE SAME
;
;       ADD TWO FRACTIONS INTO RESULT
;
        lbsr    XADDY            ; ADD FRACTIONS
        leax    -FRACT,x         ; POINT TO ENTIRE FP NUMBER
; IFCC CS  IF WAS CARRY OUT FROM ADD
        bcc     EI0457
        tst     DIDCMP,s         ; IFTST (DIDCMP,S),EQ,#0  AND WAS NOT COMPLEMENTED
        bne     EI0458
        lbsr    DNORM1           ; ADJUST FOR OVERFLOW
EI0458:                          ; ENDIF
EI0457:                          ; ENDIF
;
EI0447:                          ; ENDIF  FRACTIONS OVERLAP
;
        leay    RESULT,u
        lbsr    FPMOVE           ; MOVE FP NUMBER TO RESULT
        leax    RESULT,u         ; POINT X TO RESULT
        lbsr    TFRACT
; IFCC EQ  IF FRACTION IS ZERO
        bne     EI0459
        tst     ADUNRM,s         ; IFTST (ADUNRM,S),LT,#0  IF ONE ARG NORMALIZED
        bge     EI0460
        ldd     #ZEROEX          ; SET EXPONENT FOR NORMAL ZERO
        std     EXPR,u
EI0460:                          ; ENDIF  NORMAL RESULT
        ldy     PFPCB,u
        lda     CTL,y
        anda    #CTLRND          ; CHECK ROUNDING MODE
        cmpa    #RM              ; IF A,EQ,#RM  IF ROUND TO -INFINITY
        bne     EI0461
        lda     #$80
        sta     RESULT,u         ; SET RESULT TO -0
        bra     EI0462           ; ELSE
EI0461:
        clra                     ; IF ROUND TO +INFINITY
        sta     RESULT,u         ; SET RESULT TO +0
EI0462:                          ; ENDIF
        bra     EI0463           ; ELSE FRACTION  IS NON-ZERO
EI0459:
        tst     ADUNRM,s         ; IFTST (ADUNRM,S),LT,#0  IF ONE ARG NORMALIZED
        bge     EI0464
        lbsr    NORMQK           ; NORMALIZE RESULT
EI0464:                          ; ENDIF  ONE ARGUMENT WAS NORMALIZED
;
;    THE LOW ORDER BYTES OF THE RESULT ARE
;    OR'ED INTO THE STIKY BYTE. THE 'ROUND' ROUTINE
;    WILL 'OR' THE BITS IN THE SAME BYTE AS THE GUARD BIT
;     INTO THE STICKY BYTE.
;
        ldb     #0
        lbsr    DENORM
;
EI0463:                          ; ENDIF  FRACTION WAS ZERO TEST
;
;     FINISH PROCESSING WITH CHECKS
;   FOR EXCEPTIONAL CONDITIONS
;
        lbsr    VALID            ; CHECK FOR VALID RESULT
        leas    9,s              ; REMOVE LOCAL STORAGE
;
        rts
;***********************************************************
;
;    FSUB --
;       SUBTRACTS ARG2 FROM ARG1, LEAVING DIFFERENCE IN RESULT,
;    BY NEGATING ARG2 AND CALLING 'FADD'.
;
FSUB:   equ     *
        lda     ARG2,u
        coma
        anda    #$80             ; NEGATE ARG2
        sta     ARG2,u           ; RESTORE SIGN
        lbsr    FADD             ; AND ADD
        rts


;;; UTIL.SA
;
;
;      DEFINE EXTERNAL REFERENCES
;
;
;
;
;    REVISION HISTORY:
;      DATE       PROGRAMMER        REASON
;
;    23.MAY.80    G.WALKER          ORIGINAL
;    1.JULY.80    G.WALKER          REDUCE SIZE
;    14.JUL.80    G. STEVENS        REDUCE SIZE AND
;                                   ADD COMP2 ROUTINE
;    30.JUL.80    G. WALKER         CORRECT 'VALID' SO 'SUBIAS'
;                                     DOES NOT TRIGGER OVF TEST
;    06.AUG.80    G. WALKER         'VALID': POINT X TO RSLT FOR ROUND
;    12.AUG.80    G. STEVENS         ADD FILSKY & DENORM UTILITIES
;    06.OCT.80    G. STEVENS         FIX ADDR. MODE ERROR IN FILSKY
;    09.OCT.80    G.WALKER           FIX G-BYTE OFFSET BACK TO ORIG
;    12.DEC.80    G. STEVENS         ADD CALL TO ROUND IN 'VALID'
;    19.DEC.80    G. WALKER          CHANGE IFCC CS TO IFCC EQ
;                                    IN DNORM1.
;
;
;*****************************************************
;
;        TABLE OF FRACTION SIZES IN BYTES AND BITS.
;
FRCTAB: fcb     4,7,9,4,7        ; PRECISION IN BYTES
BITTBL: fcb     26,55,66,26,55   ; PRECISION IN BITS + GUARD BIT
;
;************************************************
;
;    XSUBY --
;        SUBTRACTS THE 9-BYTE FRACTION POINTED TO BY
;    XREG FROM THE 9-BYTE FRACTION POINTED TO BY
;    THE YREG.  RESULT IS LEFT IN FRACTION POINTED BY
;    THE XREG.
;        BASHES D AND CC.
;
XSUBY:  equ     *
; XSBTRY SUBTRACT  9 BYTES AT X FROM BYTES AT Y
        ldd     7,x
        subd    7,y
        std     7,x
        ldd     5,x
        sbcb    5+1,y
        sbca    5,y
        std     5,x
        ldd     3,x
        sbcb    3+1,y
        sbca    3,y
        std     3,x
        ldd     1,x
        sbcb    1+1,y
        sbca    1,y
        std     1,x
        ldb     0,x
        sbcb    0,y
        stb     0,x
        rts
;
;******************************************
;
;    NORMQK --
;        PERFORMS A QUICK, MULTI-BIT NORMALIZE
;    ON THE INTERNAL FP NUMBER POINTED TO BY X.
;        BASHES D AND CC.
;
NORMQK: equ     *
        lbsr    TFRACT           ; TEST FOR ZERO FRACTION
; IFCC NE
        beq     EI0465
NRMQA:  equ     *
        tst     FRACT,x          ; IFTST (FRACT,X),GE,#0
        blt     EI0466
        clra
; LSHIFT FRACT,X,9  SHIFT FRACTION LEFT ONE BIT
;
;
;  THIS MACRO DOES A LEFT SHIFT ON A MULTI-
; PRECISION OPERAND THAT IS UP TO 10 BYTES
; LONG, WHOSE MOST SIG. BYTE IS POINTED TO
; BY EITHER 0FF,X , OFF,Y , OR OFF,U; WHERE
; "OFF" IS A CONSTANT OFFSET SPECIFIED UPON
; INVOCATION OF THE MACRO. THE CARRY IS SHIFTED
; IN FROM THE LEFT.
;
; TO INVOKE LSHIFT:
;
;     LSHIFT  <"0FF">,< X,Y OR U >,< BYTE LENGTH >
;
; CHECK FOR PROPER NO. OF ARGUMENTS
;
;
; CHECK FOR PROPER POINTER REG.( X OR Y )
;
;
; CHECK NO. OF BYTES ARGUMENT; MUST BE > 0
; AND <= 10.
;
;
;
; START CODE GENERATION
;
        rol     (FRACT)+(9)-1,x
        rol     (FRACT)+(9)-2,x
        rol     (FRACT)+(9)-3,x
        rol     (FRACT)+(9)-4,x
        rol     (FRACT)+(9)-5,x
        rol     (FRACT)+(9)-6,x
        rol     (FRACT)+(9)-7,x
        rol     (FRACT)+(9)-8,x
        rol     (FRACT)+(9)-9,x
;
;
        ldd     EXP,x
        subd    #1               ; DECREMENT EXPONENT TO COMPENSATE
        std     EXP,x            ; FOR LEFT SHIFT OF FRACTION
        bra     NRMQA
EI0466:                          ; ENDIF
EI0465:                          ; ENDIF  FRACTION IS NOT ZERO
        rts
;
;**************************************************
;
;    NORM1 --
;        NORMALIZES THE INTERNAL FP NUMBER POINTED TO
;    BY THE X REGISTER ONE BIT TO THE LEFT ONLY.
;        BASHES D AND CC.
;
NORM1:  equ     *
        clra                     ; CLEAR C BIT
; LSHIFT FRACT,X,9
;
;
;  THIS MACRO DOES A LEFT SHIFT ON A MULTI-
; PRECISION OPERAND THAT IS UP TO 10 BYTES
; LONG, WHOSE MOST SIG. BYTE IS POINTED TO
; BY EITHER 0FF,X , OFF,Y , OR OFF,U; WHERE
; "OFF" IS A CONSTANT OFFSET SPECIFIED UPON
; INVOCATION OF THE MACRO. THE CARRY IS SHIFTED
; IN FROM THE LEFT.
;
; TO INVOKE LSHIFT:
;
;     LSHIFT  <"0FF">,< X,Y OR U >,< BYTE LENGTH >
;
; CHECK FOR PROPER NO. OF ARGUMENTS
;
;
; CHECK FOR PROPER POINTER REG.( X OR Y )
;
;
; CHECK NO. OF BYTES ARGUMENT; MUST BE > 0
; AND <= 10.
;
;
;
; START CODE GENERATION
;
        rol     (FRACT)+(9)-1,x
        rol     (FRACT)+(9)-2,x
        rol     (FRACT)+(9)-3,x
        rol     (FRACT)+(9)-4,x
        rol     (FRACT)+(9)-5,x
        rol     (FRACT)+(9)-6,x
        rol     (FRACT)+(9)-7,x
        rol     (FRACT)+(9)-8,x
        rol     (FRACT)+(9)-9,x
;
;
        ldd     EXP,x
        subd    #1
        std     EXP,x
        rts
;**************************************************
;
;    DNORM1 --
;        DENORMALIZES THE INTERNAL FP NUMBER POINTED
;    TO BY THE X-REGISTER ONE BIT TO THE RIGHT.
;    THE CARRY BIT IS SHIFTED INTO THE MSB AND
;    THE EXPONENT IS INCREMENTED TO MAINTAIN THE
;    NUMBER UNCHANGED IN VALUE.
;
DNORM1: equ     *
; RSHIFT FRACT,X,9
;
;
;  THIS MACRO DOES A RIGHT SHIFT ON A MULTI-
; PRECISION OPERAND THAT IS UP TO 10 BYTES
; LONG, WHOSE MOST SIG. BYTE IS POINTED TO
; BY EITHER 0FF,X , OFF,Y , OR OFF,U; WHERE
; "OFF" IS A CONSTANT OFFSET SPECIFIED UPON
; INVOCATION OF THE MACRO. THE CARRY IS SHIFTED
; IN FROM THE RIGHT.
;
;
; TO INVOKE RSHIFT:
;
;     RSHIFT  <"OFF">,< X, Y OR U >,< BYTE LENGTH >
;
; CHECK FOR PROPER NO. OF ARGUMENTS
;
;
; CHECK FOR PROPER POINTER REG.( X , Y OR U )
;
;
; CHECK NO. OF BYTES ARGUMENT; MUST BE > 0
; AND <= 10.
;
;
;
; START CODE GENERATION
;
        ror     FRACT,x
        ror     (FRACT)+1,x
        ror     (FRACT)+2,x
        ror     (FRACT)+3,x
        ror     (FRACT)+4,x
        ror     (FRACT)+5,x
        ror     (FRACT)+6,x
        ror     (FRACT)+7,x
        ror     (FRACT)+8,x
;
;
        inc     EXP+1,x
; IFCC EQ  IF CARRY OUT,
        bne     EI0467
        inc     EXP,x            ; PROPAGATE IT.
EI0467:                          ; ENDIF
        rts
;*************************************************
;
;    XADDY --
;        ADDS MANTISSA (9 BYTES LONG) POINTED TO
;    BY X-REGISTER TO MANTISSA POINTED TO BY Y-REGISTER
;    AND REPLACES X-MANTISSA WITH RESULT.  THE CARRY
;    OUT OF THE HIGH-ORDER BYTE OF RESULT IS LEFT
;    IN THE CARRY FLAG OF THE CC-REGISTER.
;        BASHES: D AND CC.
;
XADDY:  equ     *
; XPLUSY ADD  9 BYTES AT X TO BYTES AT Y
        ldd     7,x
        addd    7,y
        std     7,x
        ldd     5,x
        adcb    5+1,y
        adca    5,y
        std     5,x
        ldd     3,x
        adcb    3+1,y
        adca    3,y
        std     3,x
        ldd     1,x
        adcb    1+1,y
        adca    1,y
        std     1,x
        ldb     0,x
        adcb    0,y
        stb     0,x
        rts
;****************************************************
;
;    VALID --
;        VALIDATES THE FLOATING-POINT RESULT AND
;    CALLS THE APPROPRIATE EXCEPTION-HANDLING
;    ROUTINES, IF NECESSARY.
;
VALID:  equ     *
        lbsr    CHKUNF
; IFCC EQ  IF UNDERFLOW
        bne     EI0468
        ldx     PFPCB,u
        lda     ENB,x
        anda    #ENBUNF
; IFCC NE  IF ENABLED
        beq     EI0469
        lbsr    ADBIAS
        lbsr    ROUND            ; DELIVER ROUNDED RESULT TO TRAP HANDLER
        bra     EI0470           ; ELSE
EI0469:
        lbsr    UNFLNT
EI0470:                          ; ENDIF
        bra     EI0471           ; ELSE ROUND  AND CHECK FOR OVERFLOW
EI0468:
        leax    RESULT,u         ; POINT X TO RESULT
        lbsr    ROUND            ; ROUND RESULT
        lbsr    CKINVD           ; CHECK FOR INVALID
        lbsr    CHKOVF
; IFCC EQ  IF OVERFLOW
        bne     EI0472
        ldx     PFPCB,u
        lda     ENB,x
        anda    #ENBOVF
; IFCC NE  IF ENABLED
        beq     EI0473
        lbsr    SUBIAS
        bra     EI0474           ; ELSE
EI0473:
        lbsr    OVFLNT
EI0474:                          ; ENDIF
EI0472:                          ; ENDIF
EI0471:                          ; ENDIF
        rts
;
;    FPMOVE --
;        MOVES A FLOATING-POINT NUMBER POINTED TO
;    BY XREG TO THE MEMORY POINTED TO BY YREG.  NO
;    LOOP IS USED, SO IT IS VERY FAST.
;
;    ON EXIT:  NO REGISTERS CHANGED.
;
FPMOVE: equ     *
        pshs    cc,d
        ldq     0,x              ; MOVE OVER 4 BYTES AT A TIME
        stq     0,y
        ldq     4,x
        stq     4,y
        ldq     8,x
        stq     8,y
        lda     12,x
        sta     12,y
        puls    cc,d,pc          ; RESTORE REGS AND RETURN
;
;*****************************************************
;
;    SHIFTR --
;        THIS SUBROUTINE TAKES THE PLACE OF THE 9-BYTE
;    RIGHT SHIFT MACRO WHERE SPACE IS CRITICAL AND
;    TIME IS NOT.
;
SHIFTR: equ     *
; RSHIFT 0,X,9
;
;
;  THIS MACRO DOES A RIGHT SHIFT ON A MULTI-
; PRECISION OPERAND THAT IS UP TO 10 BYTES
; LONG, WHOSE MOST SIG. BYTE IS POINTED TO
; BY EITHER 0FF,X , OFF,Y , OR OFF,U; WHERE
; "OFF" IS A CONSTANT OFFSET SPECIFIED UPON
; INVOCATION OF THE MACRO. THE CARRY IS SHIFTED
; IN FROM THE RIGHT.
;
;
; TO INVOKE RSHIFT:
;
;     RSHIFT  <"OFF">,< X, Y OR U >,< BYTE LENGTH >
;
; CHECK FOR PROPER NO. OF ARGUMENTS
;
;
; CHECK FOR PROPER POINTER REG.( X , Y OR U )
;
;
; CHECK NO. OF BYTES ARGUMENT; MUST BE > 0
; AND <= 10.
;
;
;
; START CODE GENERATION
;
        ror     0,x
        ror     (0)+1,x
        ror     (0)+2,x
        ror     (0)+3,x
        ror     (0)+4,x
        ror     (0)+5,x
        ror     (0)+6,x
        ror     (0)+7,x
        ror     (0)+8,x
;
;
        rts
;
;*******************************************************
;
;    COMP2 --
;        PREFORMS A TWO'S COMPLEMENT ON THE VALUE
; POINTED AT BY THE X-REG. WHOSE LEAST SIGNIFICANT
; BYTE IS GIVEN BY THE OFFSET IN THE B-REG.
;
COMP2:  equ     *
;
        tfr     b,a              ; SAVE OFFSET FOR FUTURE
WH0475:
        cmpa    #0               ; WHILE A,GE,#0
        blt     EW0476
        com     a,x
        deca
;
        bra     WH0475           ; ENDWH
EW0476:
;
        lda     #01
WH0477:
        cmpb    #0               ; WHILE B,GE,#0
        blt     EW0478
        tsta                     ; IFTST A,NE
        beq     EI0479
        adda    b,x
        sta     b,x
        lda     #00
        rola
;
        bra     EI0480           ; ELSE
EI0479:
        ldb     #$FF
;
EI0480:                          ; ENDIF
        decb
        bra     WH0477           ; ENDWH
EW0478:
;
        rts                      ; RETURN
;
;
;***************************************************
;
; PROCEDURE  FILSKY
;
;     OR'S ALL BITS IN THE FRACTION AND G-BIT INTO
; THE STIKY BYTE. ALSO ZEROS OUT THE FRACTION AND THE
; GUARD BIT.
;
;  ON ENTRY: X - POINTS AT THE STACK FRAME ARGUMENT
;
;  ON EXIT: X,Y,D,CC,U,S - UNCHANGED
;
FILSKY: equ     *
;
        pshs    x,y,d,cc         ; SAVE CALLERS REGISTERS
;
; GET OFFSET TO THE G-BYTE
;
        leay    >GOSET,pcr       ; G - OFFSET TABLE
        ldb     RPREC,u          ; PRECISION INDEX
        lsrb                     ; HALVE OFFSET
        lda     b,y              ; OFFSET FROM FRACT
        adda    #FRACT           ; OFFSET FROM SIGN
;
;  START ORING THE BYTES OF FRACTION AND G-BIT INTO STIKY
; NOTE THAT THE ROUND BITS IN THE SAME BYTE AS THE G BYTE
; GET ORED AND ZEROED OUT AS WELL.
;
        clrb                     ; STIKY ACCUMULATOR
WH0481:
        cmpa    #FRACT           ; WHILE A,GE,#FRACT
        blt     EW0482
        orb     a,x
        clr     a,x
        deca
;
        bra     WH0481           ; ENDWH
EW0482:
;
        orb     STIKY,u          ; MODIFY STIKY
        stb     STIKY,u
;
;
        puls    x,y,d,cc,pc      ; RETURN
;
;
;********************************************************
;
;  PROCEDURE  DENORM
;
;    DENORMALIZES A FLOATING PT. FRACTION AND ORS THE
; BITS THAT FALL OFF THE END AS WELL AS THOSE BEYOND
; THE PROCISION OF FLOATING VALUE INTO THE STIKY BYTE.
; THE SHIFT COUNT FOR DENORMALIZING IS PASSED IN THE
; B - REG. .
;
; ON ENTRY: X - POINTS TO THE STACK FRAME ARGUMENT
;           B - CONTAINS THE SHIFT COUNT
;
; ON EXIT: X,Y,D,CC,U,S - UNCHANGED
;
DENORM: equ     *
;
        pshs    x,y,d,cc
;
        clra                     ; STIKY ACCUMULATOR
        tstb
        ble     DNOR             ; NO SHIFT
DNSHF:  andcc   #NC              ; CLEAR CARRY
        ror     FRACT,x
        ror     (FRACT)+1,x
        ror     (FRACT)+2,x
        ror     (FRACT)+3,x
        ror     (FRACT)+4,x
        ror     (FRACT)+5,x
        ror     (FRACT)+6,x
        ror     (FRACT)+7,x
        ror     (FRACT)+8,x
        bcc     DNSHF1
        rola
DNSHF1: decb
        bne     DNSHF
;
; OR ALL BYTES BEYOND THE GUARD BYTE INTO THE
; STIKY BYTE.
;
DNOR:   leay    >GOSET,pcr       ; G - BYTE OFFSET TABLE
        ldb     RPREC,u          ; GET PRECISION
        lsrb                     ; HALVE  OFFSET
        ldb     b,y              ; G- BYTE OFFSET
        subb    #3               ; NO GUARD BYTE BEFORE 3
        cmpb    #5
        bhs     DNST             ; NONE BEYOND GUARD BYTE 8
        aslb
        leay    DNORT,pcr
        jmp     b,y
DNORT:  ora     (FRACT)+4,x
        ora     (FRACT)+5,x
        ora     (FRACT)+6,x
        ora     (FRACT)+7,x
        ora     (FRACT)+8,x
DNST:   ora     STIKY,u
        sta     STIKY,u
;
;
        puls    x,y,d,cc,pc
;


;;; The module ends here, longer than the 8K ROM; no OS-9 module CRC
;;; follows.
ROMEND: equ     *
