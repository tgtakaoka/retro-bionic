;;; -*- mode: asm; mode: flyspell-prog; -*-

;;; samples/arith/fmandel.c in single precision by calls to our own fast
;;; floating point firmware (ffp.asm), in native mode with 16-bit
;;; registers: 2*A*B as FPA doubled, and squares as FPA by itself. A is
;;; FPA in the direct page and B the float X points to. A NUL from the
;;; console halts to system.
kCA:    .word   $98C8,$3D3B     ; 0.0458
kCB:    .word   $A8EB,$3DAA     ; 0.08333
k4:     .word   $0000,$4080     ; 4.0

fmandel:
        rep     #P_M            ; 16-bit memory
        longa   on
        lda     #-12
        sta     vY              ; Y=-12
loop_y:
        lda     #-49
        sta     vX              ; X=-49
loop_x:
        lda     vX
        jsr     ffpFlti
        ldx     #kCA
        jsr     ffpMul
        lda     FPA
        sta     vCA
        sta     vA
        lda     FPA+2
        sta     vCA+2
        sta     vA+2            ; A=CA=X*0.0458
        lda     vY
        jsr     ffpFlti
        ldx     #kCB
        jsr     ffpMul
        lda     FPA
        sta     vCB
        sta     vB
        lda     FPA+2
        sta     vCB+2
        sta     vB+2            ; B=CB=Y*0.08333
        stz     vI              ; I=0
loop_i:                         ; FPA=B
        ldx     #FPA
        jsr     ffpMul
        lda     FPA
        sta     vQ
        lda     FPA+2
        sta     vQ+2            ; Q=B*B
        lda     vA
        sta     FPA
        lda     vA+2
        sta     FPA+2
        ldx     #FPA
        jsr     ffpMul          ; A*A
        ldx     #vQ
        jsr     ffpSub          ; A*A-B*B
        ldx     #vCA
        jsr     ffpAdd
        lda     FPA
        sta     vT
        lda     FPA+2
        sta     vT+2            ; T=A*A-B*B+CA
        lda     vA
        sta     FPA
        lda     vA+2
        sta     FPA+2
        ldx     #vB
        jsr     ffpMul          ; A*B
        ldx     #FPA
        jsr     ffpAdd          ; 2*A*B
        ldx     #vCB
        jsr     ffpAdd
        lda     FPA
        sta     vB
        lda     FPA+2
        sta     vB+2            ; B=2*A*B+CB
        ldx     #FPA
        jsr     ffpMul
        lda     FPA
        sta     vQ
        lda     FPA+2
        sta     vQ+2            ; Q=B*B
        lda     vT
        sta     vA
        sta     FPA
        lda     vT+2
        sta     vA+2
        sta     FPA+2           ; A=T
        ldx     #FPA
        jsr     ffpMul          ; A*A
        ldx     #vQ
        jsr     ffpAdd          ; A*A+B*B
        ldx     #k4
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
        lda     vB+2
        sta     FPA+2
        jmp     loop_i          ; if I<16
print_space:
        lda     #' '
        bra     print_char
print_i:
        lda     vI
        ora     #'0'
        cmp     #'9'+1
        bcc     print_char
        adc     #'A'-'9'-1-1    ; C=1
print_char:
        jsr     putchar
        jsr     getchar
        bcs     next_x
        and     #$FF            ; B is stale; a NUL halts
        bne     next_x
        brk                     ; halt to system
        .byte   0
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
