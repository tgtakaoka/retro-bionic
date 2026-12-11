;;; -*- mode: asm; mode: flyspell-prog; -*-

;;; samples/arith/fmandel.c in the 32-bit floating point of RCA's
;;; MPM-207 by calls to mpm207fp (mpm207fp_entry.inc), loaded apart. A
;;; NUL from the console halts.

;;; Load R(MQ);R(AC) from the number at the inline address
;;; @clobber R(MA)
fld:
        lda     R4
        phi     fMA
        lda     R4
        plo     fMA
        lda     fMA
        phi     fMQ
        lda     fMA
        plo     fMQ
        lda     fMA
        phi     fAC
        ldn     fMA
        plo     fAC
        sep     R6              ; return

;;; Store R(MQ);R(AC) to the number at the inline address
;;; @clobber R(MA)
fst:
        lda     R4
        phi     fMA
        lda     R4
        plo     fMA
        ghi     fMQ
        str     fMA
        inc     fMA
        glo     fMQ
        str     fMA
        inc     fMA
        ghi     fAC
        str     fMA
        inc     fMA
        glo     fAC
        str     fMA
        sep     R6              ; return

;;; Call a two-operand function with operand #2 at the inline address
;;;   SEP R5
;;;   DC  A(fop), A(function), A(operand #2)
;;; @clobber R(MA) R7-R11 R15
fop:
        lda     R4
        phi     R15
        lda     R4
        plo     R15             ; R15=the function
        lda     R4
        phi     fMA
        lda     R4
        plo     fMA
        ldi     A.1(fop_jump)
        phi     R7
        ldi     A.0(fop_jump)
        plo     R7
        sep     R7
fop_jump:
        ghi     R15
        phi     R3
        glo     R15
        plo     R3
        sep     R3              ; it returns to fop's caller

;;; Load the signed byte at the inline address as a number
;;; @clobber R(MA) R7-R11
fldi:
        lda     R4
        phi     fMA
        lda     R4
        plo     fMA
        ldn     fMA
        plo     R7
        xri     X'80'
        shl
        ldi     0
        smbi    0
        phi     R7              ; sign extend
        lbr     FFLT

;;; Increment the signed byte at R(MA), compare it with D
;;; @return DF 0 if less than D
fincr:
        xri     X'80'
        str     R2
        sex     R2
        ldn     fMA
        adi     1
        str     fMA
        xri     X'80'
        sm                      ; DF=0 if less
        sep     R6              ; return

fmandel:
        ldi     A.1(vY)
        phi     fMA
        ldi     A.0(vY)
        plo     fMA
        ldi     -12
        str     fMA             ; Y=-12
fm_loop_y:
        ldi     A.1(vX)
        phi     fMA
        ldi     A.0(vX)
        plo     fMA
        ldi     -49
        str     fMA             ; X=-49
fm_loop_x:
        sep     R5
        dc      A(fldi), A(vX)
        sep     R5
        dc      A(fop), A(FMPY), A(c0458)
        sep     R5
        dc      A(fst), A(vCA)  ; CA=X*0.0458
        sep     R5
        dc      A(fst), A(vA)   ; A=CA
        sep     R5
        dc      A(fldi), A(vY)
        sep     R5
        dc      A(fop), A(FMPY), A(c08333)
        sep     R5
        dc      A(fst), A(vCB)  ; CB=Y*0.08333
        sep     R5
        dc      A(fst), A(vB)   ; B=CB
        ldi     A.1(vI)
        phi     fMA
        ldi     A.0(vI)
        plo     fMA
        ldi     0
        str     fMA             ; I=0
fm_loop_i:
        sep     R5
        dc      A(fld), A(vA)
        sep     R5
        dc      A(fop), A(FMPY), A(vA)
        sep     R5
        dc      A(fst), A(vP)   ; P=A*A
        sep     R5
        dc      A(fld), A(vB)
        sep     R5
        dc      A(fop), A(FMPY), A(vB)
        sep     R5
        dc      A(fst), A(vQ)   ; Q=B*B
        sep     R5
        dc      A(fld), A(vP)
        sep     R5
        dc      A(fop), A(FSUB), A(vQ)
        sep     R5
        dc      A(fop), A(FADD), A(vCA)
        sep     R5
        dc      A(fst), A(vT)   ; T=A*A-B*B+CA
        sep     R5
        dc      A(fld), A(vA)
        sep     R5
        dc      A(fop), A(FADD), A(vA)
        sep     R5
        dc      A(fop), A(FMPY), A(vB)
        sep     R5
        dc      A(fop), A(FADD), A(vCB)
        sep     R5
        dc      A(fst), A(vB)   ; B=2*A*B+CB
        sep     R5
        dc      A(fld), A(vT)
        sep     R5
        dc      A(fst), A(vA)   ; A=T
        sep     R5
        dc      A(fop), A(FMPY), A(vA)
        sep     R5
        dc      A(fst), A(vP)   ; P=A*A
        sep     R5
        dc      A(fld), A(vB)
        sep     R5
        dc      A(fop), A(FMPY), A(vB)
        sep     R5
        dc      A(fop), A(FADD), A(vP) ; A*A+B*B
        ;; Compare the positive sum with 4.0: 2**3 x 0.5
        ghi     fMQ
        xri     X'80'
        smi     X'83'
        bnf     fm_next_i       ; if exponent<3
        bnz     fm_print_i      ; if exponent>3
        glo     fMQ
        xri     X'40'
        bnz     fm_print_i
        ghi     fAC
        bnz     fm_print_i
        glo     fAC
        bnz     fm_print_i      ; if 4.0<A*A+B*B
fm_next_i:
        ldi     A.1(vI)
        phi     fMA
        ldi     A.0(vI)
        plo     fMA
        ldi     16
        sep     R5
        dc      A(fincr)        ; I+=1
        lbnf    fm_loop_i       ; if I<16
        ldi     T' '
        br      fm_print_char
fm_print_i:
        ldi     A.1(vI)
        phi     fMA
        ldi     A.0(vI)
        plo     fMA
        ldn     fMA
        smi     10
        bl      fm_print_i2     ; if I<10
        adi     T'A'-T'0'-10
fm_print_i2:
        adi     T'0'+10
fm_print_char:
        sep     R5
        dc      A(putchar)
        sep     R5
        dc      A(getchar)
        bz      fm_next_x
        glo     R7
        bnz     fm_next_x
        idl                     ; break
fm_next_x:
        ldi     A.1(vX)
        phi     fMA
        ldi     A.0(vX)
        plo     fMA
        ldi     30
        sep     R5
        dc      A(fincr)        ; X+=1
        lbnf    fm_loop_x       ; if X<30
        sep     R5
        dc      A(newline)
        ldi     A.1(vY)
        phi     fMA
        ldi     A.0(vY)
        plo     fMA
        ldi     13
        sep     R5
        dc      A(fincr)        ; Y+=1
        lbnf    fm_loop_y       ; if Y<13
        sep     R6              ; return

c0458:  dc      X'FC', X'5D', X'CC', X'64'      ; 0.0458
c08333: dc      X'FD', X'55', X'54', X'76'      ; 0.08333

vCA:    dc      0, 0, 0, 0
vCB:    dc      0, 0, 0, 0
vA:     dc      0, 0, 0, 0
vB:     dc      0, 0, 0, 0
vP:     dc      0, 0, 0, 0
vQ:     dc      0, 0, 0, 0
vT:     dc      0, 0, 0, 0
vY:     dc      0
vX:     dc      0
vI:     dc      0
