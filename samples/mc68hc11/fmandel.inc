;;; -*- mode: asm; mode: flyspell-prog; -*-

;;; samples/arith/fmandel.c in HC11FP's 32-bit floating point. A NUL
;;; from the console halts to system. It names no CPU; the MC68HC12
;;; harness includes it too.
kCA:    fdb     $7C3B,$98C8     ; 0.0458
kCB:    fdb     $7D2A,$A8EB     ; 0.08333
k4:     fdb     $8300,$0000     ; 4.0

fmandel:
        ldd     #-12
        std     vY              ; Y=-12
loop_y:
        ldd     #-49
        std     vX              ; X=-49
loop_x:
        ldd     vX
        ldx     #kCA
        ldy     #vCA
        jsr     fp_scale        ; CA=X*0.0458
        ldd     vY
        ldx     #kCB
        ldy     #vCB
        jsr     fp_scale        ; CB=Y*0.08333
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
        ldx     #vA
        ldy     #vA
        jsr     fp_mul
        ldx     #vP
        jsr     PUTFPAC1        ; P=A*A
        ldx     #vB
        ldy     #vB
        jsr     fp_mul
        ldx     #vQ
        jsr     PUTFPAC1        ; Q=B*B
        ldx     #vP
        jsr     GETFPAC1
        ldx     #vQ
        jsr     GETFPAC2
        jsr     FLTSUB          ; A*A-B*B
        ldx     #vCA
        jsr     GETFPAC2
        jsr     FLTADD
        ldx     #vP
        jsr     PUTFPAC1        ; P=A*A-B*B+CA
        ldx     #vA
        ldy     #vB
        jsr     fp_mul          ; A*B
        jsr     TFR1TO2
        jsr     FLTADD          ; 2*A*B
        ldx     #vCB
        jsr     GETFPAC2
        jsr     FLTADD
        ldx     #vB
        jsr     PUTFPAC1        ; B=2*A*B+CB
        ldd     vP
        std     vA
        ldd     vP+2
        std     vA+2            ; A=A*A-B*B+CA
        ldx     #vA
        ldy     #vA
        jsr     fp_mul
        ldx     #vP
        jsr     PUTFPAC1        ; P=A*A
        ldx     #vB
        ldy     #vB
        jsr     fp_mul          ; B*B
        ldx     #vP
        jsr     GETFPAC2
        jsr     FLTADD          ; A*A+B*B
        ldx     #k4
        jsr     GETFPAC2
        jsr     FLTCMP
        bhi     print_i         ; if 4<A*A+B*B
        inc     vI              ; I+=1
        ldaa    vI
        cmpa    #16
        bhs     print_space
        jmp     loop_i          ; if I<16
print_space:
        ldaa    #' '
        bra     print_char
print_i:
        ldx     #print_table
        ldab    vI
        abx
        ldaa    0,x
print_char:
        jsr     putchar
        jsr     getchar
        bcc     next_x          ; no char
        tsta
        bne     next_x          ; not NUL
        swi                     ; halt to system
next_x:
        ldd     vX
        addd    #1
        std     vX              ; X+=1
        cpd     #30
        bge     next_y
        jmp     loop_x          ; if X<30
next_y:
        jsr     newline
        ldd     vY
        addd    #1
        std     vY              ; Y+=1
        cpd     #13
        bge     fmandel_end
        jmp     loop_y          ; if Y<13
fmandel_end:
        rts

print_table:
        fcc     "0123456789ABCDEF"

;;; Integer times a constant
;;; @param D integer
;;; @param X constant
;;; @param Y result
fp_scale:
        std     FPACC1MN+1
        clr     FPACC1MN
        clr     FPACC1EX
        clr     MANTSGN1
        jsr     GETFPAC2        ; FPACC2=constant
        pshy
        jsr     SINT2FLT        ; FPACC1=D
        jsr     FLTMUL
        pulx
        jmp     PUTFPAC1

;;; FPACC1 = first * second
;;; @param X first operand
;;; @param Y second operand
fp_mul:
        jsr     GETFPAC1
        xgdy
        xgdx
        jsr     GETFPAC2
        jmp     FLTMUL
