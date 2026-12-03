;;; -*- mode: asm; mode: flyspell-prog; -*-

;;; samples/arith/fmandel.c in IEEE single precision by MC6839 register
;;; calls. A NUL from the console halts to system.
kCA:    fdb     $3D3B,$98C8     ; 0.0458
kCB:    fdb     $3DAA,$A8EB     ; 0.08333
k4:     fdb     $4080,$0000     ; 4.0

fmandel:
        ldd     #-12
        std     vY              ; Y=-12
loop_y:
        ldd     #-49
        std     vX              ; X=-49
loop_x:
        ldy     #vX
        ldx     #vCA
        lbsr    fp_flts         ; CA=X
        ldu     #vCA
        ldy     #kCA
        lbsr    fp_mul          ; CA=X*0.0458
        ldy     #vY
        ldx     #vCB
        lbsr    fp_flts         ; CB=Y
        ldu     #vCB
        ldy     #kCB
        lbsr    fp_mul          ; CB=Y*0.08333
        ldd     vCA
        std     vA
        ldd     vCA+2
        std     vA+2            ; A=CA
        ldd     vCB
        std     vB
        ldd     vCB+2
        std     vB+2            ; B=CB
        clr     vI              ; I=0
loop_i:
        ldu     #vA
        ldy     #vA
        ldx     #vP
        lbsr    fp_mul          ; P=A*A
        ldu     #vB
        ldy     #vB
        ldx     #vQ
        lbsr    fp_mul          ; Q=B*B
        ldu     #vP
        ldy     #vQ
        lbsr    fp_sub          ; P=A*A-B*B
        ldu     #vP
        ldy     #vCA
        lbsr    fp_add          ; P=A*A-B*B+CA
        ldu     #vA
        ldy     #vB
        ldx     #vB
        lbsr    fp_mul          ; B=A*B
        ldu     #vB
        ldy     #vB
        lbsr    fp_add          ; B=2*A*B
        ldu     #vB
        ldy     #vCB
        lbsr    fp_add          ; B=2*A*B+CB
        ldd     vP
        std     vA
        ldd     vP+2
        std     vA+2            ; A=A*A-B*B+CA
        ldu     #vA
        ldy     #vA
        ldx     #vP
        lbsr    fp_mul          ; P=A*A
        ldu     #vB
        ldy     #vB
        ldx     #vQ
        lbsr    fp_mul          ; Q=B*B
        ldu     #vP
        ldy     #vQ
        lbsr    fp_add          ; P=A*A+B*B
        ldu     #vP
        ldy     #k4
        lbsr    fp_sub          ; P=A*A+B*B-4
        ldd     vP
        bmi     next_i          ; if P<0
        bne     print_i         ; if 4<A*A+B*B
        ldd     vP+2
        bne     print_i         ; if 4<A*A+B*B
next_i:
        inc     vI              ; I+=1
        lda     vI
        cmpa    #16
        lblo    loop_i          ; if I<16
        lda     #' '
        bra     print_char
print_i:
        ldx     #print_table
        ldb     vI
        lda     b,x
print_char:
        jsr     putchar
        jsr     getchar
        bcc     next_x
        tsta
        bne     next_x
        swi                     ; halt to system
next_x:
        ldd     vX
        addd    #1
        std     vX              ; X+=1
        cmpd    #30
        lblt    loop_x          ; if X<30
        jsr     newline
        ldd     vY
        addd    #1
        std     vY              ; Y+=1
        cmpd    #13
        lblt    loop_y          ; if Y<13
        rts

print_table:
        fcc     "0123456789ABCDEF"

;;; MC6839 register calls. fp_add and fp_sub store the result in the
;;; first operand.
;;; @param U first operand
;;; @param Y second operand, or the integer of fp_flts
;;; @param X result of fp_mul and fp_flts
fp_flts:
        ldd     #fpcb
        lbsr    FPREG
        fcb     FCFLTS
        rts
fp_add:
        tfr     u,x
        ldd     #fpcb
        lbsr    FPREG
        fcb     FCADD
        rts
fp_sub:
        tfr     u,x
        ldd     #fpcb
        lbsr    FPREG
        fcb     FCSUB
        rts
fp_mul:
        ldd     #fpcb
        lbsr    FPREG
        fcb     FCMUL
        rts
