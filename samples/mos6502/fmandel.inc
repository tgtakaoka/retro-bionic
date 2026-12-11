;;; -*- mode: asm; mode: flyspell-prog; -*-

;;; samples/arith/fmandel.c in the Rankin/Wozniak floating point format
;;; by calls to their routines (wozfp.inc) through wozfp_entry.inc's jump
;;; table. Arguments go in X1/M1 and X2/M2, and each result comes back
;;; in X1/M1. A NUL from the console halts to system.
fmandel:
        ldx     #7
fmandel_k:
        lda     kCA,X
        sta     vKCA,X
        dex
        bpl     fmandel_k       ; vKCA, vKCB
        lda     #-12
        sta     vY              ; Y=-12
loop_y:
        lda     #-49
        sta     vX              ; X=-49
loop_x:
        lda     vX
        jsr     fp_float
        ldx     #vKCA
        jsr     fp_ld2
        jsr     wozfpMul
        ldx     #vCA
        jsr     fp_st1          ; CA=X*0.0458
        ldx     #vA
        jsr     fp_st1          ; A=CA
        lda     vY
        jsr     fp_float
        ldx     #vKCB
        jsr     fp_ld2
        jsr     wozfpMul
        ldx     #vCB
        jsr     fp_st1          ; CB=Y*0.08333
        ldx     #vB
        jsr     fp_st1          ; B=CB
        lda     #0
        sta     vI              ; I=0
loop_i:
        ldx     #vA
        jsr     fp_sqr
        ldx     #vP
        jsr     fp_st1          ; P=A*A
        ldx     #vB
        jsr     fp_sqr          ; B*B
        ldx     #vP
        jsr     fp_ld2
        jsr     wozfpSub        ; A*A-B*B
        ldx     #vCA
        jsr     fp_ld2
        jsr     wozfpAdd
        ldx     #vT
        jsr     fp_st1          ; T=A*A-B*B+CA
        ldx     #vA
        jsr     fp_ld1
        ldx     #vB
        jsr     fp_ld2
        jsr     wozfpMul        ; A*B
        ldx     #X1
        jsr     fp_ld2
        jsr     wozfpAdd        ; 2*A*B
        ldx     #vCB
        jsr     fp_ld2
        jsr     wozfpAdd
        ldx     #vB
        jsr     fp_st1          ; B=2*A*B+CB
        ldx     #vT
        jsr     fp_ld1
        ldx     #vA
        jsr     fp_st1          ; A=T
        ldx     #vA
        jsr     fp_sqr
        ldx     #vP
        jsr     fp_st1          ; P=A*A
        ldx     #vB
        jsr     fp_sqr          ; B*B
        ldx     #vP
        jsr     fp_ld2
        jsr     wozfpAdd        ; A*A+B*B
;;; Positive floats order as unsigned integers: compare with 4.0
        lda     X1
        cmp     #$82
        bcc     next_i
        bne     print_i         ; if 4<A*A+B*B
        lda     M1
        cmp     #$40
        bcc     next_i
        bne     print_i
        lda     M1+1
        ora     M1+2
        bne     print_i
next_i:
        inc     vI              ; I+=1
        lda     vI
        cmp     #16
        bcs     print_space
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

kCA:    .byte   $7B,$5D,$CC,$64 ; 0.0458
kCB:    .byte   $7C,$55,$54,$76 ; 0.08333

;;; X1/M1=float(A), a signed byte
;;; @clobber A X Y
fp_float:
        sta     M1+1
        ldx     #0
        ora     #0
        bpl     fp_float_hi
        dex
fp_float_hi:
        stx     M1
        jmp     wozfpFloat

;;; X1/M1=X2/M2=variable, then X1/M1=variable*variable
;;; @param X &variable
;;; @clobber A X Y
fp_sqr:
        jsr     fp_ld1
        jsr     fp_ld2
        jmp     wozfpMul

;;; X1/M1=variable
;;; @param X &variable
fp_ld1:
        lda     0,X
        sta     X1
        lda     1,X
        sta     M1
        lda     2,X
        sta     M1+1
        lda     3,X
        sta     M1+2
        rts

;;; X2/M2=variable
;;; @param X &variable
fp_ld2:
        lda     0,X
        sta     X2
        lda     1,X
        sta     M2
        lda     2,X
        sta     M2+1
        lda     3,X
        sta     M2+2
        rts

;;; variable=X1/M1
;;; @param X &variable
fp_st1:
        lda     X1
        sta     0,X
        lda     M1
        sta     1,X
        lda     M1+1
        sta     2,X
        lda     M1+2
        sta     3,X
        rts
