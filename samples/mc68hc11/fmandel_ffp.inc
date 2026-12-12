;;; -*- mode: asm; mode: flyspell-prog; -*-

;;; samples/arith/fmandel.c in single precision by calls to our own fast
;;; floating point firmware (ffp.asm), the calls of ../i8086's
;;; fmandel_ffp: 2*A*B is A*B added to itself. A is FPA in the direct
;;; page and B the float X points to. A NUL from the console halts to
;;; system.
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
        ldd     FPA
        std     vCA
        std     vA
        ldd     FPA+2
        std     vCA+2           ; CA=X*0.0458
        std     vA+2            ; A=CA
        ldd     vY
        jsr     ffpFlti
        ldx     #kCB
        jsr     ffpMul
        ldd     FPA
        std     vCB
        std     vB
        ldd     FPA+2
        std     vCB+2           ; CB=Y*0.08333
        std     vB+2            ; B=CB
        clr     vI              ; I=0
        ldd     vB
        std     FPA
        ldd     vB+2
        std     FPA+2
loop_i:                         ; FPA=B
        ldx     #vB
        jsr     ffpMul
        ldd     FPA
        std     vQ
        ldd     FPA+2
        std     vQ+2            ; Q=B*B
        ldd     vA
        std     FPA
        ldd     vA+2
        std     FPA+2
        ldx     #vA
        jsr     ffpMul          ; A*A
        ldx     #vQ
        jsr     ffpSub          ; A*A-B*B
        ldx     #vCA
        jsr     ffpAdd
        ldd     FPA
        std     vT
        ldd     FPA+2
        std     vT+2            ; T=A*A-B*B+CA
        ldd     vA
        std     FPA
        ldd     vA+2
        std     FPA+2
        ldx     #vB
        jsr     ffpMul          ; A*B
        ldx     #FPA
        jsr     ffpAdd          ; 2*A*B
        ldx     #vCB
        jsr     ffpAdd
        ldd     FPA
        std     vB
        ldd     FPA+2
        std     vB+2            ; B=2*A*B+CB
        ldd     vT
        std     vA
        ldd     vT+2
        std     vA+2            ; A=T
        ldx     #vB
        jsr     ffpMul
        ldd     FPA
        std     vQ
        ldd     FPA+2
        std     vQ+2            ; Q=B*B
        ldd     vA
        std     FPA
        ldd     vA+2
        std     FPA+2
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
        bhs     print_space
        ldd     vB
        std     FPA
        ldd     vB+2
        std     FPA+2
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
        bcc     next_x
        tsta
        bne     next_x
        swi                     ; halt to system
next_x:
        ldd     vX
        addd    #1
        std     vX              ; X+=1
        subd    #30
        bpl     next_y
        jmp     loop_x          ; if X<30
next_y:
        jsr     newline
        ldd     vY
        addd    #1
        std     vY              ; Y+=1
        subd    #13
        bpl     fmandel_end
        jmp     loop_y          ; if Y<13
fmandel_end:
        rts

print_table:
        fcc     "0123456789ABCDEF"
