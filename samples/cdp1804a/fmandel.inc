;;; -*- mode: asm; mode: flyspell-prog; -*-

;;; samples/arith/fmandel.c in the 32-bit floating point of RCA's
;;; MPM-207 by calls to mpm207fp (mpm207fp_entry.inc), loaded apart. A
;;; NUL from the console halts. A number moves between memory and
;;; R(MQ);R(AC) by RLXA and RSXD, exponent byte first.

fmandel:
        rldi    fMA, vY
        ldi     -12
        str     fMA             ; Y=-12
fm_loop_y:
        rldi    fMA, vX
        ldi     -49
        str     fMA             ; X=-49
fm_loop_x:
        rldi    fMA, vX
        scal    R4, fm_fltb
        rldi    fMA, c0458
        scal    R4, FMPY
        rldi    fMA, vCA+3
        sex     fMA
        rsxd    fAC
        rsxd    fMQ             ; CA=X*0.0458
        rldi    fMA, vA+3
        rsxd    fAC
        rsxd    fMQ             ; A=CA
        sex     R2
        rldi    fMA, vY
        scal    R4, fm_fltb
        rldi    fMA, c08333
        scal    R4, FMPY
        rldi    fMA, vCB+3
        sex     fMA
        rsxd    fAC
        rsxd    fMQ             ; CB=Y*0.08333
        rldi    fMA, vB+3
        rsxd    fAC
        rsxd    fMQ             ; B=CB
        sex     R2
        rldi    fMA, vI
        ldi     0
        str     fMA             ; I=0
fm_loop_i:
        rldi    fMA, vA
        sex     fMA
        rlxa    fMQ
        rlxa    fAC
        sex     R2
        rldi    fMA, vA
        scal    R4, FMPY
        rldi    fMA, vP+3
        sex     fMA
        rsxd    fAC
        rsxd    fMQ             ; P=A*A
        rldi    fMA, vB
        rlxa    fMQ
        rlxa    fAC
        sex     R2
        rldi    fMA, vB
        scal    R4, FMPY
        rldi    fMA, vQ+3
        sex     fMA
        rsxd    fAC
        rsxd    fMQ             ; Q=B*B
        rldi    fMA, vP
        rlxa    fMQ
        rlxa    fAC
        sex     R2
        rldi    fMA, vQ
        scal    R4, FSUB
        rldi    fMA, vCA
        scal    R4, FADD
        rldi    fMA, vT+3
        sex     fMA
        rsxd    fAC
        rsxd    fMQ             ; T=A*A-B*B+CA
        rldi    fMA, vA
        rlxa    fMQ
        rlxa    fAC
        sex     R2
        rldi    fMA, vA
        scal    R4, FADD
        rldi    fMA, vB
        scal    R4, FMPY
        rldi    fMA, vCB
        scal    R4, FADD
        rldi    fMA, vB+3
        sex     fMA
        rsxd    fAC
        rsxd    fMQ             ; B=2*A*B+CB
        rldi    fMA, vT
        rlxa    fMQ
        rlxa    fAC
        rldi    fMA, vA+3
        rsxd    fAC
        rsxd    fMQ             ; A=T
        sex     R2
        rldi    fMA, vA
        scal    R4, FMPY
        rldi    fMA, vP+3
        sex     fMA
        rsxd    fAC
        rsxd    fMQ             ; P=A*A
        rldi    fMA, vB
        rlxa    fMQ
        rlxa    fAC
        sex     R2
        rldi    fMA, vB
        scal    R4, FMPY
        rldi    fMA, vP
        scal    R4, FADD        ; A*A+B*B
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
        rldi    fMA, vI
        ldn     fMA
        adi     1
        str     fMA             ; I+=1
        smi     16
        lbnf    fm_loop_i       ; if I<16
        ldi     T' '
        br      fm_print_char
fm_print_i:
        rldi    fMA, vI
        ldn     fMA
        smi     10
        bl      fm_print_i2     ; if I<10
        adi     T'A'-T'0'-10
fm_print_i2:
        adi     T'0'+10
fm_print_char:
        scal    R4, putchar
        scal    R4, getchar
        bz      fm_next_x
        glo     R7
        bnz     fm_next_x
        idl                     ; break
fm_next_x:
        rldi    fMA, vX
        ldn     fMA
        adi     1
        str     fMA             ; X+=1
        xri     X'80'
        smi     X'80'+30
        lbnf    fm_loop_x       ; if X<30
        scal    R4, newline
        rldi    fMA, vY
        ldn     fMA
        adi     1
        str     fMA             ; Y+=1
        xri     X'80'
        smi     X'80'+13
        lbnf    fm_loop_y       ; if Y<13
        sret    R4

;;; Load the signed byte at R(MA) as a number
;;; @clobber R(MA) R5-R11 X
fm_fltb:
        ldn     fMA
        plo     R7
        xri     X'80'
        shl
        ldi     0
        smbi    0
        phi     R7              ; sign extend
        lbr     FFLT            ; it returns to fm_fltb's caller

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
