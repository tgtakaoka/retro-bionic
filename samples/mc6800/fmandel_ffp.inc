;;; -*- mode: asm; mode: flyspell-prog; -*-

;;; ../mc6801/fmandel_ffp.inc in MC6800 code: samples/arith/fmandel.c in
;;; single precision by calls to our own fast floating point firmware
;;; (ffp.asm), 2*A*B as A*B added to itself. A is FPA in the direct page
;;; and B the float X points to. A NUL from the console halts to system.
kCA:    fdb     $3D3B,$98C8     ; 0.0458
kCB:    fdb     $3DAA,$A8EB     ; 0.08333
k4:     fdb     $4080,$0000     ; 4.0

fmandel:
        ldx     #-12
        stx     vY              ; Y=-12
loop_y:
        ldx     #-49
        stx     vX              ; X=-49
loop_x:
        ldaa    vX
        ldab    vX+1
        jsr     ffpFlti
        ldx     #kCA
        jsr     ffpMul
        ldx     FPA
        stx     vCA
        stx     vA
        ldx     FPA+2
        stx     vCA+2           ; CA=X*0.0458
        stx     vA+2            ; A=CA
        ldaa    vY
        ldab    vY+1
        jsr     ffpFlti
        ldx     #kCB
        jsr     ffpMul
        ldx     FPA
        stx     vCB
        stx     vB
        ldx     FPA+2
        stx     vCB+2           ; CB=Y*0.08333
        stx     vB+2            ; B=CB
        clr     vI              ; I=0
        ldx     vB
        stx     FPA
        ldx     vB+2
        stx     FPA+2
loop_i:                         ; FPA=B
        ldx     #vB
        jsr     ffpMul
        ldx     FPA
        stx     vQ
        ldx     FPA+2
        stx     vQ+2            ; Q=B*B
        ldx     vA
        stx     FPA
        ldx     vA+2
        stx     FPA+2
        ldx     #vA
        jsr     ffpMul          ; A*A
        ldx     #vQ
        jsr     ffpSub          ; A*A-B*B
        ldx     #vCA
        jsr     ffpAdd
        ldx     FPA
        stx     vT
        ldx     FPA+2
        stx     vT+2            ; T=A*A-B*B+CA
        ldx     vA
        stx     FPA
        ldx     vA+2
        stx     FPA+2
        ldx     #vB
        jsr     ffpMul          ; A*B
        ldx     #FPA
        jsr     ffpAdd          ; 2*A*B
        ldx     #vCB
        jsr     ffpAdd
        ldx     FPA
        stx     vB
        ldx     FPA+2
        stx     vB+2            ; B=2*A*B+CB
        ldx     vT
        stx     vA
        ldx     vT+2
        stx     vA+2            ; A=T
        ldx     #vB
        jsr     ffpMul
        ldx     FPA
        stx     vQ
        ldx     FPA+2
        stx     vQ+2            ; Q=B*B
        ldx     vA
        stx     FPA
        ldx     vA+2
        stx     FPA+2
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
        ldx     vB
        stx     FPA
        ldx     vB+2
        stx     FPA+2
        jmp     loop_i          ; if I<16
print_space:
        ldaa    #' '
        bra     print_char
print_i:
        ldaa    vI
        adda    #'0'
        cmpa    #'9'+1
        blo     print_char
        adda    #'A'-'9'-1
print_char:
        jsr     putchar
        jsr     getchar
        bcc     next_x
        tsta
        bne     next_x
        swi                     ; halt to system
next_x:
        ldx     vX
        inx
        stx     vX              ; X+=1
        cpx     #30
        beq     next_y
        jmp     loop_x          ; if X<30
next_y:
        jsr     newline
        ldx     vY
        inx
        stx     vY              ; Y+=1
        cpx     #13
        beq     fmandel_end
        jmp     loop_y          ; if Y<13
fmandel_end:
        rts
