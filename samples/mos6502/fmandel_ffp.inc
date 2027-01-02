;;; -*- mode: asm; mode: flyspell-prog; -*-

;;; samples/arith/fmandel.c in single precision by calls to our own fast
;;; floating point firmware (ffp.asm): 2*A*B as FPA doubled, and squares
;;; as FPA by itself. A is FPA in the zero page and B the float there
;;; that X points to. A NUL from the console halts to system.
fmandel:
        ldx     #12-1
fmandel_k:
        lda     kCA,X
        sta     vKCA,X
        dex
        bpl     fmandel_k       ; vKCA, vKCB, vK4
        lda     #-12
        sta     vY              ; Y=-12
loop_y:
        lda     #-49
        sta     vX              ; X=-49
loop_x:
        lda     vX
        jsr     fp_float
        ldx     #vKCA
        jsr     ffpMul
        lda     FPA
        sta     vCA
        sta     vA
        lda     FPA+1
        sta     vCA+1
        sta     vA+1
        lda     FPA+2
        sta     vCA+2
        sta     vA+2
        lda     FPA+3
        sta     vCA+3
        sta     vA+3            ; A=CA=X*0.0458
        lda     vY
        jsr     fp_float
        ldx     #vKCB
        jsr     ffpMul
        lda     FPA
        sta     vCB
        sta     vB
        lda     FPA+1
        sta     vCB+1
        sta     vB+1
        lda     FPA+2
        sta     vCB+2
        sta     vB+2
        lda     FPA+3
        sta     vCB+3
        sta     vB+3            ; B=CB=Y*0.08333
        lda     #0
        sta     vI              ; I=0
loop_i:                         ; FPA=B
        ldx     #FPA
        jsr     ffpMul
        lda     FPA
        sta     vQ
        lda     FPA+1
        sta     vQ+1
        lda     FPA+2
        sta     vQ+2
        lda     FPA+3
        sta     vQ+3            ; Q=B*B
        lda     vA
        sta     FPA
        lda     vA+1
        sta     FPA+1
        lda     vA+2
        sta     FPA+2
        lda     vA+3
        sta     FPA+3
        ldx     #FPA
        jsr     ffpMul          ; A*A
        ldx     #vQ
        jsr     ffpSub          ; A*A-B*B
        ldx     #vCA
        jsr     ffpAdd
        lda     FPA
        sta     vT
        lda     FPA+1
        sta     vT+1
        lda     FPA+2
        sta     vT+2
        lda     FPA+3
        sta     vT+3            ; T=A*A-B*B+CA
        lda     vA
        sta     FPA
        lda     vA+1
        sta     FPA+1
        lda     vA+2
        sta     FPA+2
        lda     vA+3
        sta     FPA+3
        ldx     #vB
        jsr     ffpMul          ; A*B
        ldx     #FPA
        jsr     ffpAdd          ; 2*A*B
        ldx     #vCB
        jsr     ffpAdd
        lda     FPA
        sta     vB
        lda     FPA+1
        sta     vB+1
        lda     FPA+2
        sta     vB+2
        lda     FPA+3
        sta     vB+3            ; B=2*A*B+CB
        ldx     #FPA
        jsr     ffpMul
        lda     FPA
        sta     vQ
        lda     FPA+1
        sta     vQ+1
        lda     FPA+2
        sta     vQ+2
        lda     FPA+3
        sta     vQ+3            ; Q=B*B
        lda     vT
        sta     vA
        sta     FPA
        lda     vT+1
        sta     vA+1
        sta     FPA+1
        lda     vT+2
        sta     vA+2
        sta     FPA+2
        lda     vT+3
        sta     vA+3
        sta     FPA+3           ; A=T
        ldx     #FPA
        jsr     ffpMul          ; A*A
        ldx     #vQ
        jsr     ffpAdd          ; A*A+B*B
        ldx     #vK4
        jsr     ffpCmp
        bmi     next_i
        bne     print_i         ; if A*A+B*B>4
next_i:
        inc     vI              ; I+=1
        lda     vI
        cmp     #16
        bcs     print_space
        lda     vB
        sta     FPA
        lda     vB+1
        sta     FPA+1
        lda     vB+2
        sta     FPA+2
        lda     vB+3
        sta     FPA+3
        jmp     loop_i          ; if I<16
print_space:
        lda     #' '
        bne     print_char      ; always branch
print_i:
        lda     vI
        cmp     #10
        bcc     print_dec       ; if I<10
        adc     #'A'-10-1       ; C=1
        bne     print_char      ; always branch
print_dec:
        adc     #'0'            ; C=0
print_char:
        jsr     putchar
        jsr     getchar
        bcs     next_x
        ora     #0
        bne     next_x
        brk                     ; halt to system
        .byte   0
next_x:
        inc     vX              ; X+=1
        lda     vX
        cmp     #30
        bpl     next_y          ; if X>=30
        jmp     loop_x
next_y:
        jsr     newline
        inc     vY              ; Y+=1
        lda     vY
        cmp     #13
        bpl     fmandel_end     ; if Y>=13
        jmp     loop_y
fmandel_end:
        rts

kCA:    .byte   $C8,$98,$3B,$3D ; 0.0458
kCB:    .byte   $EB,$A8,$AA,$3D ; 0.08333
k4:     .byte   $00,$00,$80,$40 ; 4.0

;;; FPA=float(A), a signed byte
;;; @clobber A X Y
fp_float:
        ldx     #0
        ora     #0
        bpl     fp_float_hi
        dex
fp_float_hi:
        jmp     ffpFlti
