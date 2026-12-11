;;; -*- mode: asm; mode: flyspell-prog; -*-

;;; samples/arith/fmandel.c in IEEE single precision by calls to Zilog's
;;; Z8 floating point library (z8fp.inc). The library takes all of its
;;; working registers, so this runs in the FP_RP group; operand A is
;;; R0-R3 and B R8-R11, exponent byte first, and R12, which the library
;;; leaves alone, points at a variable. A NUL from the console halts the
;;; CPU.

fmandel:
        push    RP
        srp     #FP_RP
        setrp   FP_RP
        ld      vY, #HIGH -12   ; Y=-12
        ld      vY+1, #LOW -12
loop_y:
        ld      vX, #HIGH -49   ; X=-49
        ld      vX+1, #LOW -49
loop_x:
        ld      R2, vX
        ld      R3, vX+1
        call    fp_flt
        ld      R8, #%3D
        ld      R9, #%3B
        ld      R10, #%98
        ld      R11, #%C8       ; 0.0458
        call    z8fpMul
        ld      R12, #vCA
        call    fp_sta          ; CA=X*0.0458
        ld      R12, #vA
        call    fp_sta          ; A=CA
        ld      R2, vY
        ld      R3, vY+1
        call    fp_flt
        ld      R8, #%3D
        ld      R9, #%AA
        ld      R10, #%A8
        ld      R11, #%EB       ; 0.08333
        call    z8fpMul
        ld      R12, #vCB
        call    fp_sta          ; CB=Y*0.08333
        ld      R12, #vB
        call    fp_sta          ; B=CB
        clr     vI              ; I=0
loop_i:
        ld      R12, #vA
        call    fp_sqr
        ld      R12, #vP
        call    fp_sta          ; P=A*A
        ld      R12, #vB
        call    fp_sqr
        ld      R12, #vQ
        call    fp_sta          ; Q=B*B
        ld      R12, #vP
        call    fp_lda
        ld      R12, #vQ
        call    fp_ldb
        call    z8fpSub         ; A*A-B*B
        ld      R12, #vCA
        call    fp_ldb
        call    z8fpAdd
        ld      R12, #vT
        call    fp_sta          ; T=A*A-B*B+CA
        ld      R12, #vA
        call    fp_lda
        ld      R8, #%40
        clr     R9
        clr     R10
        clr     R11             ; 2.0
        call    z8fpMul         ; 2*A
        ld      R12, #vB
        call    fp_ldb
        call    z8fpMul         ; 2*A*B
        ld      R12, #vCB
        call    fp_ldb
        call    z8fpAdd
        ld      R12, #vB
        call    fp_sta          ; B=2*A*B+CB
        ld      vA, vT
        ld      vA+1, vT+1
        ld      vA+2, vT+2
        ld      vA+3, vT+3      ; A=T
        ld      R12, #vA
        call    fp_sqr
        ld      R12, #vP
        call    fp_sta          ; P=A*A
        ld      R12, #vB
        call    fp_sqr
        ld      R12, #vQ
        call    fp_sta          ; Q=B*B
        ld      R12, #vP
        call    fp_lda
        ld      R12, #vQ
        call    fp_ldb
        call    z8fpAdd         ; A*A+B*B
        ;; Positive floats order as unsigned integers: compare with 4.0
        tm      R0, #%80
        jr      nz, next_i      ; negative
        cp      R0, #%40
        jr      ugt, print_i    ; if A*A+B*B>4
        jr      ult, next_i
        cp      R1, #%80
        jr      ugt, print_i
        jr      ult, next_i
        or      R2, R3
        jr      nz, print_i
next_i:
        inc     vI              ; I+=1
        cp      vI, #16
        jp      ult, loop_i     ; if I<16
        ld      R0, #' '
        jr      print_char
print_i:
        ld      R0, vI
        add     R0, #'0'
        cp      R0, #'9'+1
        jr      c, print_char   ; if I<10
        add     R0, #'A'-'0'-10
print_char:
        call    putchar
        call    getchar
        jr      nc, next_x      ; no input
        or      R0, R0
        jr      nz, next_x
        halt                    ; NUL received
next_x:
        incw    vX
        ld      R0, vX
        or      R0, R0
        jp      nz, loop_x      ; if X<0
        ld      R0, vX+1
        sub     R0, #30
        jp      mi, loop_x      ; if X<30
        call    newline
        incw    vY
        ld      R0, vY
        or      R0, R0
        jp      nz, loop_y      ; if Y<0
        ld      R0, vY+1
        sub     R0, #13
        jp      lt, loop_y      ; if Y<13
        pop     RP
        ret

;;; Integer to float. z8fpFlo takes a sign and a 15-bit magnitude.
;;; @param RR2 integer
;;; @return R0-R3 float
fp_flt:
        tm      R2, #%80
        jp      z, z8fpFlo
        com     R2
        com     R3
        add     R3, #1
        adc     R2, #0          ; magnitude
        or      R2, #%80        ; sign
        jp      z8fpFlo

;;; Square a variable
;;; @param R12 variable
;;; @return R0-R3 its square
fp_sqr:
        call    fp_lda
        sub     R12, #3
        call    fp_ldb
        jp      z8fpMul

;;; Load a variable into A
;;; @param R12 variable
;;; @clobber R12
fp_lda:
        ld      R0, @R12
        inc     R12
        ld      R1, @R12
        inc     R12
        ld      R2, @R12
        inc     R12
        ld      R3, @R12
        ret

;;; Load a variable into B
;;; @param R12 variable
;;; @clobber R12
fp_ldb:
        ld      R8, @R12
        inc     R12
        ld      R9, @R12
        inc     R12
        ld      R10, @R12
        inc     R12
        ld      R11, @R12
        ret

;;; Store A into a variable
;;; @param R12 variable
;;; @clobber R12
fp_sta:
        ld      @R12, R0
        inc     R12
        ld      @R12, R1
        inc     R12
        ld      @R12, R2
        inc     R12
        ld      @R12, R3
        ret

        setrp   -1
