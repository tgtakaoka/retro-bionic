;;; -*- mode: asm; mode: flyspell-prog; -*-
;;; HC11FP behind the MC6839 interface: a package to load at the MC6839
;;; ROM's address in its place, with FPREG, the register call, at +$3D
;;; and FPSTAK, the stack call, at +$3F, the opcode byte after the call
;;; and the operands where the MC6839 takes them. Values are IEEE single
;;; precision at the interface and HC11FP's format inside, the same 24-bit
;;; mantissa under an exponent 2 larger. The includer defines FPACC1EX to
;;; MANTSGN2 as the first ten bytes of this package's frame, F_FPACC,
;;; and includes the HC11FP port after this.
;;;
;;; Only the interface is MC6839's. ADD, SUB, MUL, DIV and SQRT are
;;; HC11FP's routines, rounding their own way whatever the control byte
;;; says; FLTS is SINT2FLT; INT, FIXS, ABS, NEG, MOV and the four
;;; compares work on the IEEE bits. Single precision only: REM, FIXD,
;;; FLTD, BINDEC, DECBIN, a double or extended operand and an infinity,
;;; a NaN or a magnitude from 2^127 up signal an invalid operation and
;;; return a NaN; a denormal reads as zero and a result too small for a
;;; normal is an underflow to zero. The status bits, the secondary
;;; status and the traps through the control block are the MC6839's, but
;;; a trap handler gets no stack frame, and inexact is never signaled.

;;; MC6839 opcodes, bits 0-5 the function
FCADD:  equ     0
FCSUB:  equ     2
FCMUL:  equ     4
FCDIV:  equ     6
FCREM:  equ     8
FCCMP:  equ     10
FCTCMP: equ     12
FCPCMP: equ     14
FCTPCM: equ     16
FCSQRT: equ     18
FCINT:  equ     20
FCFIXS: equ     22
FCFIXD: equ     24
FCMOV:  equ     26
FCBNDC: equ     28
FCAB:   equ     30
FCNEG:  equ     32
FCDCBN: equ     34
FCFLTS: equ     36
FCFLTD: equ     38
FCMAX:  equ     FCFLTD
TONUN:  equ     $40             ; opcode bit: trap on unordered

;;; The control block
CTL:    equ     0               ; control byte: precision, rounding
ENB:    equ     1               ; trap enables
ERR:    equ     2               ; status
SS:     equ     3               ; secondary status, the invalid operation
TRAPV:  equ     4               ; trap handler
CTLSIZ: equ     $E0
CTLRND: equ     $06
ERRIOP: equ     $01
ERROVF: equ     $02
ERRUNF: equ     $04
ERRDZ:  equ     $08
ERRUN:  equ     $10
ERRIOV: equ     $20
ENBUN:  equ     $10

;;; Compare relations, the predicate bits of the parameter word
REL_UN: equ     $01
REL_LT: equ     $02
REL_EQ: equ     $04
REL_GT: equ     $08
REL_NE: equ     $10


;;; The frame U points to
F_FPACC: equ    0               ; FPACC1EX to MANTSGN2
F_RES:  equ     10              ; the IEEE result
F_TST:  equ     14              ; status of this call
F_TSS:  equ     15              ; secondary status of this call
F_FUNCT: equ    16              ; opcode
F_STK:  equ     17              ; 0 register call, 1 stack call
F_FPCB: equ     18              ; ^FPCB
F_WORK: equ     20              ; 4 bytes for INT, FIXS and the compares
F_EXP:  equ     24              ; INT's exponent, DIV's sign
F_SZ:   equ     25              ; operand size of the control byte's precision
F_ZSGN: equ     26              ; sign of a zero result
F_SIZE: equ     27
;;; the caller's registers above it
R_CC:   equ     F_SIZE
R_D:    equ     F_SIZE+1
R_X:    equ     F_SIZE+3
R_Y:    equ     F_SIZE+5
R_U:    equ     F_SIZE+7
R_PC:   equ     F_SIZE+9
S_FPCB: equ     F_SIZE+11       ; stack call: ^FPCB
S_TOS:  equ     F_SIZE+13       ; stack call: the first operand

HCFPBASE:
        fcc     "HC11FP (AN974) BEHIND THE MC6839 INTERFACE"
        fcb     0
        org     HCFPBASE+$3D
FPREG:  bra     REGST
FPSTAK: bra     STKST

REGST:  pshs    u,y,x,d,cc
        leas    -F_SIZE,s
        leau    ,s
        clr     F_STK,u
        ldd     R_D,u
        bra     ENTRY
STKST:  pshs    u,y,x,d,cc
        leas    -F_SIZE,s
        leau    ,s
        lda     #1
        sta     F_STK,u
        ldd     S_FPCB,u
ENTRY:  std     F_FPCB,u
        lda     [F_FPCB,u]
        lsra
        lsra
        lsra
        lsra
        lsra
        leax    SIZTAB,pcr
        lda     a,x
        sta     F_SZ,u
        ldx     R_PC,u
        lda     ,x+             ; the opcode
        stx     R_PC,u          ; return past it
        sta     F_FUNCT,u
        clr     F_TST,u
        clr     F_TSS,u
        clr     F_ZSGN,u
        anda    #$3F
        cmpa    #FCMAX
        bls     ENTRY1
        leay    R_PC+2,u        ; an illegal opcode returns at once
        lbra    EXIT
ENTRY1: leax    REGJT,pcr
        tst     F_STK,u
        beq     ENTRY2
        leax    STKJT,pcr
ENTRY2: ldd     a,x
        jmp     d,x

;;; Operand sizes of the precisions: single, double, extended, extended
;;; forced to single or double
SIZTAB: fcb     4,8,10,10,10,10,10,10

REGJT:  fdb     RDYAD-REGJT     ; ADD
        fdb     RDYAD-REGJT     ; SUB
        fdb     RDYAD-REGJT     ; MUL
        fdb     RDYAD-REGJT     ; DIV
        fdb     RDYAD-REGJT     ; REM
        fdb     RCMP-REGJT      ; CMP
        fdb     RCMP-REGJT      ; TCMP
        fdb     RCMP-REGJT      ; PCMP
        fdb     RCMP-REGJT      ; TPCMP
        fdb     RMON-REGJT      ; SQRT
        fdb     RMON-REGJT      ; INT
        fdb     RFIXS-REGJT     ; FIXS
        fdb     RIOP-REGJT      ; FIXD
        fdb     RMOV-REGJT      ; MOV
        fdb     RIOP-REGJT      ; BINDEC
        fdb     RMON-REGJT      ; ABS
        fdb     RMON-REGJT      ; NEG
        fdb     RIOP-REGJT      ; DECBIN
        fdb     RFLTS-REGJT     ; FLTS
        fdb     RIOP-REGJT      ; FLTD

STKJT:  fdb     SDYAD-STKJT     ; ADD
        fdb     SDYAD-STKJT     ; SUB
        fdb     SDYAD-STKJT     ; MUL
        fdb     SDYAD-STKJT     ; DIV
        fdb     SDYAD-STKJT     ; REM
        fdb     SCMP-STKJT      ; CMP
        fdb     SCMP-STKJT      ; TCMP
        fdb     SCMP-STKJT      ; PCMP
        fdb     SCMP-STKJT      ; TPCMP
        fdb     SMON-STKJT      ; SQRT
        fdb     SMON-STKJT      ; INT
        fdb     SFIXS-STKJT     ; FIXS
        fdb     SFIXD-STKJT     ; FIXD
        fdb     SMOV-STKJT      ; MOV
        fdb     SBNDC-STKJT     ; BINDEC
        fdb     SMON-STKJT      ; ABS
        fdb     SMON-STKJT      ; NEG
        fdb     SDCBN-STKJT     ; DECBIN
        fdb     SFLTS-STKJT     ; FLTS
        fdb     SFLTD-STKJT     ; FLTD

;;; Register calls: U ^ARG1, Y ^ARG2, X ^RESULT, D ^FPCB; a compare's
;;; parameter word in X, a move's in U.
RDYAD:  ldx     R_U,u
        ldy     R_Y,u
        lbsr    DYAD
RSTORE: ldx     R_X,u
        lbsr    TRAP
        bcc     REXIT
        lbsr    PUTRES
REXIT:  leay    R_PC+2,u
        lbra    EXIT

RMON:   ldy     R_Y,u
        lbsr    MONAD
        bra     RSTORE

RFIXS:  ldy     R_Y,u
        lbsr    FIXS
        ldx     R_X,u
        lbsr    TRAP
        bcc     REXIT
        ldd     F_RES,u
        std     ,x
        bra     REXIT

RFLTS:  ldy     R_Y,u
        lbsr    FLTS
        bra     RSTORE

RMOV:   ldd     R_U,u
        ldy     R_Y,u
        lbsr    MOVE
        bra     RSTORE

RIOP:   lbsr    IOPNAN          ; status only
        lbsr    TRAP
        bra     REXIT

RCMP:   ldd     R_X,u
        ldx     R_U,u
        ldy     R_Y,u
        lbsr    COMPAR
        lbsr    TRAP
        bcc     REXIT
        lda     F_FUNCT,u
        anda    #$3F
        cmpa    #FCPCMP
        blo     REXIT           ; CC already set
        lda     R_CC,u
        anda    #$FB
        tst     F_RES,u         ; $00 if the predicate is true
        bne     RCMP1
        ora     #$04            ; Z
RCMP1:  sta     R_CC,u
        bra     REXIT

;;; Stack calls: the operands above ^FPCB, ARG2 below ARG1, each the
;;; control byte's size; the result replaces them, and the stack moves
;;; to the result, past everything else.
SDYAD:  leay    S_TOS,u         ; ARG2
        ldb     F_SZ,u
        leax    b,y             ; ARG1
        lbsr    DYAD
        ldb     F_SZ,u
        leax    S_TOS,u
        leax    b,x
SSTORE: lbsr    TRAP
        bcc     SEXIT
        lbsr    PUTRES
SEXIT:  tfr     x,y             ; the result is at the top
        lbra    EXIT

SMON:   leay    S_TOS,u
        lbsr    MONAD
        leax    S_TOS,u
        bra     SSTORE

SFIXS:  leay    S_TOS,u
        lda     R_CC,u          ; a stack call leaves CC alone
        pshs    a
        lbsr    FIXS
        puls    a
        sta     R_CC,u
        ldb     F_SZ,u
        leax    S_TOS-2,u
        leax    b,x             ; the integer's two bytes end the operand
        lbsr    TRAP
        bcc     SEXIT
        ldd     F_RES,u
        std     ,x
        bra     SEXIT

SFIXD:  lbsr    IOPNAN          ; the 4-byte integer ends the operand
        lbsr    TRAP
        ldb     F_SZ,u
        leax    S_TOS-4,u
        leax    b,x
        bra     SEXIT

SFLTS:  leay    S_TOS,u
        lbsr    FLTS
        ldb     F_SZ,u          ; the result ends where the integer did
        negb
        leax    S_TOS+2,u
        leax    b,x
        bra     SSTORE

SFLTD:  lbsr    IOPNAN
        lbsr    TRAP
        ldb     F_SZ,u
        negb
        leax    S_TOS+4,u
        leax    b,x
        bra     SEXIT

SMOV:   ldd     S_TOS,u         ; parameter word
        leay    S_TOS+2,u
        lbsr    MOVE
        ldb     S_TOS+1,u       ; the result ends where the source did
        andb    #$70
        lsrb
        lsrb
        lsrb
        lsrb
        leax    SIZTAB,pcr
        lda     b,x             ; size of the source
        ldb     S_TOS+1,u
        andb    #$07
        ldb     b,x             ; size of the destination
        pshs    b
        suba    ,s+
        leax    S_TOS+2,u
        leax    a,x
        lbra    SSTORE

SDCBN:  lbsr    IOPNAN          ; a 26-byte string
        lbsr    TRAP
        ldb     F_SZ,u
        negb
        leax    S_TOS+26,u
        leax    b,x
        lbra    SEXIT

SBNDC:  lbsr    IOPNAN          ; K and the operand become a 26-byte
        lbsr    TRAP            ; string
        ldb     F_SZ,u
        leax    S_TOS+1-26,u
        leax    b,x
        lbra    SEXIT

SCMP:   ldd     S_TOS,u         ; parameter word
        pshs    b
        andb    #$07
        leax    SIZTAB,pcr
        lda     b,x             ; size of ARG2
        leay    S_TOS+2,u
        leax    a,y             ; ARG1
        puls    b
        pshs    x,b
        lda     S_TOS,u
        lbsr    COMPAR
        lbsr    TRAP
        puls    b,x
        lsrb
        lsrb
        lsrb
        lsrb
        leay    SIZTAB,pcr
        ldb     b,y             ; size of ARG1
        leay    b,x             ; above ARG1
        lda     F_FUNCT,u
        anda    #$3F
        cmpa    #FCPCMP
        blo     SCMP1
        lda     F_RES,u         ; a predicate leaves its byte
        sta     ,-y
SCMP1:  lbra    EXIT

;;; Dyadic: ARG1 at X, ARG2 at Y into F_RES.
DYAD:   lbsr    SINGLE
        bcs     DYAD9
        pshs    y
        leay    FPACC1EX,u
        lbsr    GETIEEE         ; ARG1 -> FPACC1
        puls    x
        bcs     DYAD8
        leay    FPACC2EX,u
        lbsr    GETIEEE         ; ARG2 -> FPACC2
        bcs     DYAD8
        lda     MANTSGN1,u      ; signs of a zero result: x*0, x/y, 0/x
        eora    MANTSGN2,u
        sta     F_EXP,u
        lda     F_FUNCT,u
        anda    #$3F
        cmpa    #FCADD
        bne     DYAD1
        lda     MANTSGN1,u      ; -0 + -0
        anda    MANTSGN2,u
        sta     F_ZSGN,u
        jsr     FLTADD
        lbra    RESULT
DYAD1:  cmpa    #FCSUB
        bne     DYAD2
        lda     MANTSGN2,u      ; -0 - +0
        coma
        anda    MANTSGN1,u
        sta     F_ZSGN,u
        jsr     FLTSUB
        lbra    RESULT
DYAD2:  ldb     F_EXP,u
        stb     F_ZSGN,u
        cmpa    #FCMUL
        bne     DYAD3
        jsr     FLTMUL
        lbra    RESULT
DYAD3:  cmpa    #FCDIV
        bne     DYAD8           ; REM
        jsr     FLTDIV
        bcc     DYAD4
        cmpa    #DIV0ERR        ; FLTDIV leaves FPACC1 alone on it
        bne     DYAD7
        ldd     FPACC1EX,u
        bne     DYAD6
        ldd     FPACC1MN+1,u
        bne     DYAD6
        lbsr    IOPNAN          ; 0/0
        lda     #4
        sta     F_TSS,u
        rts
DYAD6:  ldb     F_EXP,u
        stb     MANTSGN1,u      ; the sign of the infinite quotient
        lda     #DIV0ERR
DYAD7:  orcc    #1
DYAD4:  lbra    RESULT
DYAD8:  lbra    IOPNAN
DYAD9:  rts

;;; Monadic: the operand at Y into F_RES.
MONAD:  lbsr    SINGLE
        bcs     DYAD9
        ldd     ,y
        std     F_RES,u
        ldd     2,y
        std     F_RES+2,u
        lda     F_FUNCT,u
        anda    #$3F
        cmpa    #FCAB
        bne     MONAD1
        lda     F_RES,u
        anda    #$7F
        sta     F_RES,u
        rts
MONAD1: cmpa    #FCNEG
        bne     MONAD2
        lda     F_RES,u
        eora    #$80
        sta     F_RES,u
        rts
MONAD2: cmpa    #FCSQRT
        lbne    INTRES          ; INT, and FIXS through it
        ldd     ,y
        anda    #$7F
        ora     1,y
        ora     2,y
        ora     3,y
        beq     DYAD9           ; the square root of a zero is itself
        tfr     y,x
        leay    FPACC1EX,u
        lbsr    GETIEEE
        bcs     DYAD8
        jsr     FLTSQR
        lbra    RESULT

;;; Move: parameter word in D, source at Y, into F_RES. Single to single
;;; only: any other move stores nothing.
MOVE:   andb    #$77            ; source and destination precisions
        beq     MOVE1
        clr     F_SZ,u          ; no result
        lbra    IOPNAN
MOVE1:  ldd     ,y
        std     F_RES,u
        ldd     2,y
        std     F_RES+2,u
        rts

;;; An invalid operation: the status and a NaN, with C set.
IOPNAN: lda     F_TST,u
        ora     #ERRIOP
        sta     F_TST,u
        lda     #1
        sta     F_TSS,u
        ldd     R_PC,u          ; a NaN holding the caller's address, as
        lsra                    ; the MC6839's: $7F800000 + PC * $40
        rorb
        lsra
        rorb
        ora     #$80
        std     F_RES+1,u
        lda     #$7F
        sta     F_RES,u
        ldb     R_PC+1,u
        andb    #3
        lda     #$40
        mul
        stb     F_RES+3,u
        orcc    #1
        rts

;;; C set, after an invalid operation, unless the control block asks for
;;; single precision.
SINGLE: lda     F_SZ,u
        cmpa    #4
        bne     IOPNAN
        andcc   #$FE
        rts

;;; FLTS: the 16-bit integer at Y into F_RES.
FLTS:   bsr     SINGLE
        bcs     FLTS1
        ldd     ,y
        std     FPACC1MN+1,u
        clr     FPACC1MN,u
        clr     FPACC1EX,u
        clr     MANTSGN1,u
        jsr     SINT2FLT
        andcc   #$FE
        lbra    RESULT
FLTS1:  rts

;;; FIXS: the operand at Y, rounded to an integer the control byte's
;;; way, as a 16-bit integer in F_RES, and the caller's N and Z set by
;;; it, V by an overflow, as the MC6839 does.
FIXS:   lbsr    MONAD           ; F_RES = INT(operand)
        tst     F_TST,u
        bne     FIXS9
        lda     R_CC,u
        anda    #$F0
        sta     R_CC,u
        ldd     F_RES,u
        lslb
        rola                    ; exponent
        cmpa    #255
        beq     FIXS6           ; infinity or NaN
        cmpa    #127
        blo     FIXS0           ; zero
        cmpa    #127+15
        bhs     FIXS8           ; 2^15 and up, -32768 too
        nega
        adda    #127+23         ; right shifts to the integer, 9 to 23
        sta     F_WORK,u
        ldb     F_RES+1,u
        orb     #$80
        stb     F_WORK+1,u
        ldd     F_RES+2,u
        std     F_WORK+2,u
FIXS3:  lsr     F_WORK+1,u
        ror     F_WORK+2,u
        ror     F_WORK+3,u
        dec     F_WORK,u
        bne     FIXS3
        ldd     F_WORK+2,u
        tst     F_RES,u
        bpl     FIXS7
        coma
        comb
        addd    #1
        pshs    a
        lda     #$08            ; N
        bra     FIXS5
FIXS0:  ldd     #0
        pshs    a
        lda     #$04            ; Z
FIXS5:  ora     R_CC,u
        sta     R_CC,u
        puls    a
FIXS7:  std     F_RES,u
FIXS9:  rts
FIXS6:  lbra    IOPNAN
FIXS8:  lda     F_TST,u
        ora     #ERRIOV
        sta     F_TST,u
        ldd     #$7FFF
        pshs    a
        lda     #$02            ; V
        tst     F_RES,u
        bpl     FIXS5
        lda     #$0A            ; N and V
        ldb     #$80
        stb     ,s
        clrb
        bra     FIXS5

;;; INT: F_RES rounded to an integral value the control byte's way.
INTRES: ldd     F_RES,u
        lslb
        rola                    ; exponent
        cmpa    #255
        beq     FIXS6           ; infinity or NaN
        cmpa    #127+23
        bhs     INT9            ; already integral
        sta     F_EXP,u
        cmpa    #127
        bhs     INT2
;;; Below 1: zero or one.
        tsta
        beq     INTZ            ; zero or denormal
        lda     [F_FPCB,u]
        anda    #CTLRND
        beq     INTRN0
        cmpa    #2
        beq     INTZ            ; to zero
        cmpa    #4
        beq     INTRP0
        tst     F_RES,u         ; to minus infinity
        bmi     INT1
        bra     INTZ
INTRP0: tst     F_RES,u         ; to plus infinity
        bmi     INTZ
        bra     INT1
INTRN0: lda     F_EXP,u         ; to nearest: one above a half
        cmpa    #126
        bne     INTZ
        lda     F_RES+1,u
        anda    #$7F
        ora     F_RES+2,u
        ora     F_RES+3,u
        beq     INTZ            ; a half rounds to the even zero
INT1:   ldd     #$3F80
        bra     INTSGN
INTZ:   ldd     #0
INTSGN: tst     F_RES,u
        bpl     INTSG1
        ora     #$80
INTSG1: std     F_RES,u
        ldd     #0
        std     F_RES+2,u
INT9:   rts
;;; 1 up to 2^23: shift the fraction out, noting the round and sticky
;;; bits, round, and shift back.
INT2:   nega
        adda    #127+23         ; fraction bits, 1 to 23
        sta     F_WORK,u
        ldb     F_RES+1,u
        orb     #$80
        stb     F_WORK+1,u
        ldd     F_RES+2,u
        std     F_WORK+2,u
        clrb                    ; bit 1 round, bit 0 sticky
INT3:   lsr     F_WORK+1,u
        ror     F_WORK+2,u
        ror     F_WORK+3,u
        bitb    #2              ; the logic keeps C
        beq     INT4
        orb     #1
INT4:   andb    #$FD
        bcc     INT5
        orb     #2
INT5:   dec     F_WORK,u
        bne     INT3
        lda     [F_FPCB,u]
        anda    #CTLRND
        beq     INTRN
        cmpa    #2
        beq     INTDN           ; to zero
        cmpa    #4
        beq     INTRP
        tst     F_RES,u         ; to minus infinity
        bpl     INTDN
        bra     INTINX
INTRP:  tst     F_RES,u         ; to plus infinity
        bmi     INTDN
INTINX: tstb
        beq     INTDN           ; exact
        bra     INTUP
INTRN:  bitb    #2              ; to nearest, a tie to even
        beq     INTDN
        bitb    #1
        bne     INTUP
        lda     F_WORK+3,u
        lsra
        bcc     INTDN
INTUP:  inc     F_WORK+3,u
        bne     INTDN
        inc     F_WORK+2,u
        bne     INTDN
        inc     F_WORK+1,u
INTDN:  lda     F_EXP,u
        nega
        adda    #127+23
        sta     F_WORK,u
INT6:   lsl     F_WORK+3,u
        rol     F_WORK+2,u
        rol     F_WORK+1,u
        dec     F_WORK,u
        bne     INT6
        lda     F_WORK+1,u      ; zero only past 2^24, rounded up
        ora     F_WORK+2,u
        ora     F_WORK+3,u
        bne     INT7
        inc     F_EXP,u
        lda     #$80
        sta     F_WORK+1,u
INT7:   ldb     F_WORK+1,u
        lslb                    ; drop the hidden bit
        lda     F_RES,u
        anda    #$80
        sta     F_WORK,u        ; sign
        lda     F_EXP,u
        lsra
        rorb
        ora     F_WORK,u
        std     F_RES,u
        ldd     F_WORK+2,u
        std     F_RES+2,u
        rts

;;; Compare ARG1 at X with ARG2 at Y, the parameter word in D: the
;;; predicate's truth in F_RES ($00 true), or a relation in the caller's
;;; CC. Single precision only.
COMPAR: sta     F_WORK,u        ; predicate bits
        andb    #$77
        lbne    IOPNAN
        pshs    y
        leay    FPACC1EX,u
        bsr     KEY             ; ARG1 as an unsigned key
        puls    x
        bcs     CMPUN
        leay    FPACC1EX+4,u
        bsr     KEY             ; ARG2
        bcs     CMPUN
        ldd     FPACC1EX,u
        cmpd    FPACC1EX+4,u
        bne     CMP1
        ldd     FPACC1EX+2,u
        cmpd    FPACC1EX+6,u
CMP1:   beq     CMPEQ
        blo     CMPLT
        ldb     #REL_GT
        bra     CMPEND
CMPEQ:  ldb     #REL_EQ
        bra     CMPEND
CMPLT:  ldb     #REL_LT
        bra     CMPEND
CMPUN:  lda     F_TST,u
        ora     #ERRUN
        sta     F_TST,u
        ldb     #REL_UN
CMPEND: lda     F_FUNCT,u
        anda    #$3F
        cmpa    #FCPCMP
        bhs     CMPPR
        lda     R_CC,u          ; N less, Z equal, C unordered
        anda    #$F0
        cmpb    #REL_LT
        bne     CMPE1
        ora     #$08
CMPE1:  cmpb    #REL_EQ
        bne     CMPE2
        ora     #$04
CMPE2:  cmpb    #REL_UN
        bne     CMPE3
        ora     #$01
CMPE3:  sta     R_CC,u
        rts
CMPPR:  clr     F_RES,u
        bitb    #REL_EQ
        bne     CMPP1
        orb     #REL_NE
CMPP1:  cmpb    #REL_UN|REL_NE
        bne     CMPP2
        lda     F_WORK,u        ; unordered affirms only <>
        cmpa    #REL_NE
        beq     CMPP3
CMPP2:  andb    F_WORK,u
        bne     CMPP3
        com     F_RES,u         ; false
CMPP3:  rts

;;; The IEEE single at X as a key at Y that compares unsigned, both zeros
;;; equal; C set for a NaN.
KEY:    ldd     ,x
        std     ,y
        ldd     2,x
        std     2,y
        lda     ,y
        lsla
        ldb     1,y
        rolb
        rola                    ; exponent
        cmpa    #255
        bne     KEY1
        lda     1,y             ; NaN, or infinity
        anda    #$7F
        ora     2,y
        ora     3,y
        bne     KEYNAN
KEY1:   lda     ,y
        anda    #$7F
        ora     1,y
        ora     2,y
        ora     3,y
        bne     KEY2
        clr     ,y              ; zero: $80000000
KEY2:   lda     ,y
        bmi     KEYNEG
        ora     #$80
        sta     ,y
        andcc   #$FE
        rts
KEYNEG: com     ,y
        com     1,y
        com     2,y
        com     3,y
        andcc   #$FE
        rts
KEYNAN: orcc    #1
        rts

;;; The IEEE single at X into the FPACC at Y; C set if it does not fit.
GETIEEE: ldd    ,x
        clr     4,y
        tsta
        bpl     GETIE1
        com     4,y
GETIE1: lslb
        rola                    ; exponent
        beq     GETIEZ          ; zero or denormal
        cmpa    #254
        bhs     GETIEX
        adda    #2
        sta     ,y
        orcc    #1
        rorb                    ; the hidden bit
        stb     1,y
        ldd     2,x
        std     2,y
        andcc   #$FE
        rts
GETIEZ: clr     ,y
        clr     1,y
        clr     2,y
        clr     3,y
        andcc   #$FE
        rts
GETIEX: orcc    #1
        rts

;;; FPACC1 into F_RES, after an HC11FP routine returning C and A.
RESULT: bcc     RESOK
        cmpa    #OVFERR
        beq     RESOVF
        cmpa    #UNFERR
        beq     RESUNF
        cmpa    #DIV0ERR
        lbne    IOPNAN
        lda     #ERRDZ
        bra     RESINF
RESOVF: lda     #ERROVF
RESINF: ora     F_TST,u
        sta     F_TST,u
        ldd     #$7F80
        bra     RESSGN
RESOK:  lda     FPACC1EX,u
        beq     RESZER
        cmpa    #2
        bls     RESUNF          ; below the smallest normal
        suba    #2
        ldb     FPACC1MN,u
        lslb                    ; drop the hidden bit
        lsra
        rorb
        tst     MANTSGN1,u
        bpl     RESOK1
        ora     #$80
RESOK1: std     F_RES,u
        ldd     FPACC1MN+1,u
        std     F_RES+2,u
        rts
RESUNF: lda     F_TST,u
        ora     #ERRUNF
        sta     F_TST,u
        ldd     #0
RESSGN: tst     MANTSGN1,u
        bpl     RESSG1
        ora     #$80
RESSG1: std     F_RES,u
        ldd     #0
        std     F_RES+2,u
        rts
RESZER: ldd     #0
        tst     F_ZSGN,u
        bpl     RESZE1
        lda     #$80
RESZE1: std     F_RES,u
        clra
        std     F_RES+2,u
        rts

;;; The result to X, when single.
PUTRES: lda     F_SZ,u
        cmpa    #4
        bne     PUTRE1
        ldd     F_RES,u
        std     ,x
        ldd     F_RES+2,u
        std     2,x
PUTRE1: rts

;;; Record this call's status in the control block and call the trap
;;; handler of the lowest enabled error; C set if there was no trap and
;;; the result is to be returned.
TRAP:   lda     F_TST,u
        bne     TRAP1
        orcc    #1
        rts
TRAP1:  pshs    x
        ldx     F_FPCB,u
        bita    #ERRIOP
        beq     TRAP2
        ldb     F_TSS,u
        stb     SS,x
TRAP2:  ora     ERR,x
        sta     ERR,x
        ldb     ENB,x
        lda     F_FUNCT,u
        bita    #TONUN
        beq     TRAP3
        orb     #ENBUN
TRAP3:  andb    F_TST,u
        beq     TRAP5
        lda     #-1
TRAP4:  inca
        lsrb
        bcc     TRAP4
        pshs    u,y,x,d         ; C set
        jsr     [TRAPV,x]       ; A the error's bit number, X ^FPCB
        puls    u,y,x,d         ; the handler's C: return the result?
        puls    x,pc
TRAP5:  orcc    #1
        puls    x,pc

;;; Return with S at Y: move the caller's registers and return address
;;; just below it, and pull them.
EXIT:   leax    R_CC,u
        leay    -11,y
        pshs    x
        cmpy    ,s++
        beq     EXIT3
        blo     EXIT1
        leax    11,x            ; up: from the top
        leay    11,y
        ldb     #11
EXIT2:  lda     ,-x
        sta     ,-y
        decb
        bne     EXIT2
        bra     EXIT3
EXIT1:  ldb     #11             ; down: from the bottom
EXIT4:  lda     ,x+
        sta     ,y+
        decb
        bne     EXIT4
        leay    -11,y
EXIT3:  leas    ,y
        puls    u,y,x,d,cc,pc
