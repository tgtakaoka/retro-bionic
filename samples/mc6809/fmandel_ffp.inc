;;; -*- mode: asm; mode: flyspell-prog; -*-

;;; samples/arith/fmandel.c in single precision by calls to our own fast
;;; floating point firmware (ffp.asm), the calls of ../i8086's
;;; fmandel_ffp: 2*A*B is A*B added to itself. A is D:X and B the float
;;; Y points to. A NUL from the console halts to system.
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
        ldd     vX
        jsr     ffpFlti
        ldy     #kCA
        jsr     ffpMul
        std     vCA
        stx     vCA+2           ; CA=X*0.0458
        std     vA
        stx     vA+2            ; A=CA
        ldd     vY
        jsr     ffpFlti
        ldy     #kCB
        jsr     ffpMul
        std     vCB
        stx     vCB+2           ; CB=Y*0.08333
        std     vB
        stx     vB+2            ; B=CB
        clr     vI              ; I=0
loop_i:
        ldd     vB
        ldx     vB+2
        ldy     #vB
        jsr     ffpMul
        std     vQ
        stx     vQ+2            ; Q=B*B
        ldd     vA
        ldx     vA+2
        ldy     #vA
        jsr     ffpMul          ; A*A
        ldy     #vQ
        jsr     ffpSub          ; A*A-B*B
        ldy     #vCA
        jsr     ffpAdd
        std     vT
        stx     vT+2            ; T=A*A-B*B+CA
        ldd     vA
        ldx     vA+2
        ldy     #vB
        jsr     ffpMul
        std     vP
        stx     vP+2            ; P=A*B
        ldy     #vP
        jsr     ffpAdd          ; 2*A*B
        ldy     #vCB
        jsr     ffpAdd
        std     vB
        stx     vB+2            ; B=2*A*B+CB
        ldd     vT
        std     vA
        ldd     vT+2
        std     vA+2            ; A=T
        ldd     vB
        ldx     vB+2
        ldy     #vB
        jsr     ffpMul
        std     vQ
        stx     vQ+2            ; Q=B*B
        ldd     vA
        ldx     vA+2
        ldy     #vA
        jsr     ffpMul          ; A*A
        ldy     #vQ
        jsr     ffpAdd          ; A*A+B*B
        ldy     #k4
        jsr     ffpCmp
        bgt     print_i         ; if A*A+B*B>4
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
