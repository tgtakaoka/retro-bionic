;;; -*- mode: asm; mode: flyspell-prog; -*-

;;; samples/arith/fmandel.c in IEEE single precision by calls to Intel's
;;; FPAL96 (fpal96.inc), which works on its accumulator FPACC, takes a
;;; real operand pushed high word first, pops it, and returns FPST's
;;; result in PLMREG. A NUL from the console halts. Called with
;;; interrupts disabled; enables them.
fmandel:
        ei
        ld      vY, #-12        ; Y=-12
loop_y:
        ld      vX, #-49        ; X=-49
loop_x:
        ld      HL, vX
        di
        scall   fp_ldint
        ld      HL, #c0458
        di
        scall   fp_mul
        ld      HL, #vCA
        di
        scall   fp_st           ; CA=X*0.0458
        ld      vA, vCA
        ld      vA+2, vCA+2     ; A=CA
        ld      HL, vY
        di
        scall   fp_ldint
        ld      HL, #c08333
        di
        scall   fp_mul
        ld      HL, #vCB
        di
        scall   fp_st           ; CB=Y*0.08333
        ld      vB, vCB
        ld      vB+2, vCB+2     ; B=CB
        clrb    vI              ; I=0
loop_i:
        ld      HL, #vA
        di
        scall   fp_sqr
        ld      HL, #vP
        di
        scall   fp_st           ; P=A*A
        ld      HL, #vB
        di
        scall   fp_sqr
        ld      HL, #vQ
        di
        scall   fp_st           ; Q=B*B
        ld      HL, #vP
        di
        scall   fp_ld
        ld      HL, #vQ
        di
        scall   fp_sub          ; A*A-B*B
        ld      HL, #vCA
        di
        scall   fp_add
        ld      HL, #vT
        di
        scall   fp_st           ; T=A*A-B*B+CA
        ld      HL, #vA
        di
        scall   fp_ld
        ld      HL, #c2
        di
        scall   fp_mul          ; 2*A
        ld      HL, #vB
        di
        scall   fp_mul          ; 2*A*B
        ld      HL, #vCB
        di
        scall   fp_add
        ld      HL, #vB
        di
        scall   fp_st           ; B=2*A*B+CB
        ld      vA, vT
        ld      vA+2, vT+2      ; A=T
        ld      HL, #vA
        di
        scall   fp_sqr
        ld      HL, #vP
        di
        scall   fp_st           ; P=A*A
        ld      HL, #vB
        di
        scall   fp_sqr
        ld      HL, #vQ
        di
        scall   fp_st           ; Q=B*B
        ld      HL, #vP
        di
        scall   fp_ld
        ld      HL, #vQ
        di
        scall   fp_add          ; A*A+B*B
        di
        lcall   FPST
        ei
        ;; Positive reals order as unsigned integers: compare with 4.0
        cmp     PLMREG+2, #4080H
        jh      print_i         ; if A*A+B*B>4
        jne     next_i
        cmp     PLMREG, ZERO
        jne     print_i
next_i:
        incb    vI              ; I+=1
        cmpb    vI, #16
        jge     print_space     ; if I>=16
        ljmp    loop_i          ; if I<16
print_space:
        ldb     A, #' '
        sjmp    print_char
print_i:
        ldb     A, vI
        addb    A, #'0'
        cmpb    A, #'9'
        jle     print_char
        addb    A, #'A'-'9'-1
print_char:
        di
        scall   putchar
        di
        scall   getchar
        jnc     next_x
        orb     A, A
        jne     next_x

halt_to_system:
        ld      HL, #VEC_TRAP
        st      HL, VEC_TRAP    ; halt to system
        trap

next_x:
        inc     vX
        cmp     vX, #30
        jge     next_y          ; if X>=30
        ljmp    loop_x          ; if X<30
next_y:
        di
        scall   newline
        inc     vY
        cmp     vY, #13
        jge     fmandel_end     ; if Y>=13
        ljmp    loop_y          ; if Y<13
fmandel_end:
        ret

        align   2
c0458:  dcl     3D3B98C8H       ; 0.0458
c08333: dcl     3DAAA8EBH       ; 0.08333
c2:     dcl     40000000H       ; 2.0

;;; Each of these is called with interrupts disabled, calls FPAL96 with
;;; them disabled, and enables them.

;;; FPACC=integer
;;; @param HL integer
fp_ldint:
        ld      LV, HL
        ext     LV
        push    LV+2
        push    LV
        lcall   FPLDINT
        ei
        ret

;;; FPACC=variable
;;; @param HL variable
fp_ld:
        push    2[HL]
        push    [HL]
        lcall   FPLD
        ei
        ret

;;; FPACC=variable*variable
;;; @param HL variable
fp_sqr:
        push    2[HL]
        push    [HL]
        lcall   FPLD
        ;; fall through

;;; FPACC*=variable
;;; @param HL variable
fp_mul:
        push    2[HL]
        push    [HL]
        lcall   FPMUL
        ei
        ret

;;; FPACC+=variable
;;; @param HL variable
fp_add:
        push    2[HL]
        push    [HL]
        lcall   FPADD
        ei
        ret

;;; FPACC-=variable
;;; @param HL variable
fp_sub:
        push    2[HL]
        push    [HL]
        lcall   FPSUB
        ei
        ret

;;; variable=FPACC
;;; @param HL variable
fp_st:
        lcall   FPST
        st      PLMREG, [HL]
        st      PLMREG+2, 2[HL]
        ei
        ret
