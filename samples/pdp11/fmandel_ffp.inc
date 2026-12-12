;;; -*- mode: asm; mode: flyspell-prog; -*-

;;; samples/arith/fmandel.c in single precision by calls to our own
;;; fast floating point firmware (ffp.asm), in the order of
;;; ../mc68000's calls to MC68343 FFP: 2*A*B is A*B added to itself.
;;; Each float is two words, the high word first; A*A and then T stay in
;;; R4:R5, which the firmware keeps. A NUL from the console halts to
;;; system.

;;; 32-bit float variables
vCA:    .blkw   2
vCB:    .blkw   2
vA:     .blkw   2
vB:     .blkw   2
;;; 16-bit integer variables
vY:     .blkw   1
vX:     .blkw   1
vI:     .blkw   1

fmandel:
        mov     #-12., vY       ; Y=-12
fmandel_y:
        mov     #-49., vX       ; X=-49
fmandel_x:
        mov     vX, r1
        jsr     pc, @#ffpFlti
        mov     #036473, r2
        mov     #114310, r3     ; 0.0458
        jsr     pc, @#ffpMul
        mov     r0, vCA
        mov     r1, vCA+2       ; CA=X*0.0458
        mov     r0, vA
        mov     r1, vA+2        ; A=CA
        mov     vY, r1
        jsr     pc, @#ffpFlti
        mov     #036652, r2
        mov     #124353, r3     ; 0.08333
        jsr     pc, @#ffpMul
        mov     r0, vCB
        mov     r1, vCB+2       ; CB=Y*0.08333
        mov     r0, vB
        mov     r1, vB+2        ; B=CB
        clr     vI              ; I=0
fmandel_i:
        mov     vA, r0
        mov     vA+2, r1
        mov     r0, r2
        mov     r1, r3
        jsr     pc, @#ffpMul
        mov     r0, r4
        mov     r1, r5          ; R4:R5=A*A
        mov     vB, r0
        mov     vB+2, r1
        mov     r0, r2
        mov     r1, r3
        jsr     pc, @#ffpMul    ; B*B
        mov     r0, r2
        mov     r1, r3
        mov     r4, r0
        mov     r5, r1
        jsr     pc, @#ffpSub    ; A*A-B*B
        mov     vCA, r2
        mov     vCA+2, r3
        jsr     pc, @#ffpAdd
        mov     r0, r4
        mov     r1, r5          ; R4:R5=T=A*A-B*B+CA
        mov     vA, r0
        mov     vA+2, r1
        mov     vB, r2
        mov     vB+2, r3
        jsr     pc, @#ffpMul    ; A*B
        mov     r0, r2
        mov     r1, r3
        jsr     pc, @#ffpAdd    ; 2*A*B
        mov     vCB, r2
        mov     vCB+2, r3
        jsr     pc, @#ffpAdd
        mov     r0, vB
        mov     r1, vB+2        ; B=2*A*B+CB
        mov     r4, vA
        mov     r5, vA+2        ; A=T
        mov     r4, r0
        mov     r5, r1
        mov     r4, r2
        mov     r5, r3
        jsr     pc, @#ffpMul
        mov     r0, r4
        mov     r1, r5          ; R4:R5=A*A
        mov     vB, r0
        mov     vB+2, r1
        mov     r0, r2
        mov     r1, r3
        jsr     pc, @#ffpMul    ; B*B
        mov     r4, r2
        mov     r5, r3
        jsr     pc, @#ffpAdd    ; A*A+B*B
        mov     #040200, r2
        clr     r3              ; 4.0
        jsr     pc, @#ffpCmp
        bgt     fmandel_print_i ; if A*A+B*B>4
        inc     vI              ; I+=1
        cmp     vI, #16.
        bhis    fmandel_print_space
        jmp     fmandel_i       ; if I<16
fmandel_print_space:
        movb    #' , r0
        br      fmandel_print_char
fmandel_print_i:
        mov     vI, r1
        movb    fmandel_table(r1), r0
fmandel_print_char:
        jsr     pc, putchar
        jsr     pc, getchar
        bcc     fmandel_next_x  ; no input
        tstb    r0
        bne     fmandel_next_x
        bpt                     ; halt to system
fmandel_next_x:
        inc     vX              ; X+=1
        cmp     vX, #30.
        beq     fmandel_next_y
        jmp     fmandel_x       ; if X<30
fmandel_next_y:
        jsr     pc, newline
        inc     vY              ; Y+=1
        cmp     vY, #13.
        beq     fmandel_end
        jmp     fmandel_y       ; if Y<13
fmandel_end:
        rts     pc

fmandel_table:
        .ascii  "0123456789ABCDEF"
