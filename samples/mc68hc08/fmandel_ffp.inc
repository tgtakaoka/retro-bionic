;;; -*- mode: asm; mode: flyspell-prog; -*-

;;; samples/arith/fmandel.c in single precision by calls to our own fast
;;; floating point firmware (ffp.asm), the calls of ../i8086's
;;; fmandel_ffp: 2*A*B is A*B added to itself. The A register points to
;;; A and X to B, both in page 0, and the result is in FPA; the library
;;; clears H. ../mc6805/fmandel_ffp.inc with floats moved by LDHX and
;;; STHX. A NUL from the console halts to system.
fmandel:
        clrh
        ldx     #k_end-k_start-1
fmandel_k:
        lda     k_start,x
        sta     kCA,x           ; the constants to page 0
        decx
        bpl     fmandel_k
        lda     #-12
        sta     vY              ; Y=-12
loop_y:
        lda     #-49
        sta     vX              ; X=-49
loop_x:
        clrx
        lda     vX
        bpl     loop_x_float
        decx
loop_x_float:
        jsr     ffpFlti
        lda     #FPA
        ldx     #kCA
        jsr     ffpMul
        ldhx    FPA
        sthx    vCA
        sthx    vA
        ldhx    FPA+2
        sthx    vCA+2
        sthx    vA+2            ; A=CA=X*0.0458
        clrx
        lda     vY
        bpl     loop_y_float
        decx
loop_y_float:
        jsr     ffpFlti
        lda     #FPA
        ldx     #kCB
        jsr     ffpMul
        ldhx    FPA
        sthx    vCB
        sthx    vB
        ldhx    FPA+2
        sthx    vCB+2
        sthx    vB+2            ; B=CB=Y*0.08333
        clr     vI              ; I=0
loop_i:
        lda     COP_RESET       ; service the MC68HC08's COP, a mask option
        sta     COP_RESET
        lda     #vB
        tax
        jsr     ffpMul
        ldhx    FPA
        sthx    vQ
        ldhx    FPA+2
        sthx    vQ+2            ; Q=B*B
        lda     #vA
        tax
        jsr     ffpMul          ; A*A
        lda     #FPA
        ldx     #vQ
        jsr     ffpSub          ; A*A-B*B
        lda     #FPA
        ldx     #vCA
        jsr     ffpAdd
        ldhx    FPA
        sthx    vT
        ldhx    FPA+2
        sthx    vT+2            ; T=A*A-B*B+CA
        lda     #vA
        ldx     #vB
        jsr     ffpMul
        ldhx    FPA
        sthx    vP
        ldhx    FPA+2
        sthx    vP+2            ; P=A*B
        lda     #FPA
        ldx     #vP
        jsr     ffpAdd          ; 2*A*B
        lda     #FPA
        ldx     #vCB
        jsr     ffpAdd
        ldhx    FPA
        sthx    vB
        ldhx    FPA+2
        sthx    vB+2            ; B=2*A*B+CB
        ldhx    vT
        sthx    vA
        ldhx    vT+2
        sthx    vA+2            ; A=T
        lda     #vB
        tax
        jsr     ffpMul
        ldhx    FPA
        sthx    vQ
        ldhx    FPA+2
        sthx    vQ+2            ; Q=B*B
        lda     #vA
        tax
        jsr     ffpMul          ; A*A
        lda     #FPA
        ldx     #vQ
        jsr     ffpAdd          ; A*A+B*B
        lda     #FPA
        ldx     #k4
        jsr     ffpCmp
        bhi     print_i         ; if A*A+B*B>4
        inc     vI              ; I+=1
        lda     vI
        cmp     #16
        bhs     print_space
        jmp     loop_i          ; if I<16
print_space:
        lda     #' '
        bra     print_char
print_i:
        clrh
        ldx     vI
        lda     print_table,x
print_char:
        jsr     putchar
        jsr     getchar
        bcc     next_x
        tsta
        bne     next_x
        swi                     ; halt to system
next_x:
        inc     vX              ; X+=1
        lda     vX
        cmp     #30
        beq     next_y
        jmp     loop_x          ; if X<30
next_y:
        jsr     newline
        inc     vY              ; Y+=1
        lda     vY
        cmp     #13
        beq     fmandel_end
        jmp     loop_y          ; if Y<13
fmandel_end:
        rts

;;; kCA, kCB and k4 in page 0 start as these
k_start:
        fcb     $3D,$3B,$98,$C8 ; 0.0458
        fcb     $3D,$AA,$A8,$EB ; 0.08333
        fcb     $40,$80,$00,$00 ; 4.0
k_end:

print_table:
        fcc     "0123456789ABCDEF"
