;;; -*- mode: asm; mode: flyspell-prog; -*-

;;; samples/arith/fmandel.c in single precision by calls to our own fast
;;; floating point firmware (ffp.asm), the calls of ../mc6809's
;;; fmandel_ffp with A*B ahead of A*A, so that the new A needs no
;;; temporary: 2*A*B is A*B added to itself. A is E:D and B the float X
;;; points to. A NUL from the console halts to system.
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
        ldx     #kCA
        jsr     ffpMul
        sted    vCA             ; CA=X*0.0458
        sted    vA              ; A=CA
        ldd     vY
        jsr     ffpFlti
        ldx     #kCB
        jsr     ffpMul
        sted    vCB             ; CB=Y*0.08333
        sted    vB              ; B=CB
        clr     vI              ; I=0
loop_i:
        lded    vB
        ldx     #vB
        jsr     ffpMul
        sted    vQ              ; Q=B*B
        lded    vA
        ldx     #vB
        jsr     ffpMul
        sted    vP              ; P=A*B
        lded    vA
        ldx     #vA
        jsr     ffpMul          ; A*A
        ldx     #vQ
        jsr     ffpSub          ; A*A-B*B
        ldx     #vCA
        jsr     ffpAdd
        sted    vA              ; A=A*A-B*B+CA
        lded    vP
        ldx     #vP
        jsr     ffpAdd          ; 2*A*B
        ldx     #vCB
        jsr     ffpAdd
        sted    vB              ; B=2*A*B+CB
        ldx     #vB
        jsr     ffpMul
        sted    vQ              ; Q=B*B
        lded    vA
        ldx     #vA
        jsr     ffpMul          ; A*A
        ldx     #vQ
        jsr     ffpAdd          ; A*A+B*B
        ldx     #k4
        jsr     ffpCmp
        bgt     print_i         ; if A*A+B*B>4
        inc     vI              ; I+=1
        ldaa    vI
        cmpa    #16
        lblo    loop_i          ; if I<16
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
        bcc     next_x
        tsta
        bne     next_x
        swi                     ; halt to system
next_x:
        ldd     vX
        addd    #1
        std     vX              ; X+=1
        cpd     #30
        lblt    loop_x          ; if X<30
        jsr     newline
        ldd     vY
        addd    #1
        std     vY              ; Y+=1
        cpd     #13
        lblt    loop_y          ; if Y<13
        rts

print_table:
        fcc     "0123456789ABCDEF"
