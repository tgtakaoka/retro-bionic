;;; -*- mode: asm; mode: flyspell-prog; -*-

;;; samples/arith/fmandel.c in single precision by calls to our own fast
;;; floating point firmware (ffp.asm), the calls of ../i8086's
;;; fmandel_ffp: 2*A*B is A*B added to itself. A is FPA on-chip and B
;;; the float P3 points to. A NUL from the console halts to system.
kCA:    .dbyte  X'98C8, X'3D3B  ; 0.0458
kCB:    .dbyte  X'A8EB, X'3DAA  ; 0.08333
k4:     .dbyte  X'0000, X'4080  ; 4.0

fmandel:
        ld      EA, =-12
        st      EA, vY          ; Y=-12
loop_y:
        ld      EA, =-49
        st      EA, vX          ; X=-49
loop_x:
        ld      EA, vX
        jsr     ffpFlti
        ld      P3, =kCA
        jsr     ffpMul
        ld      EA, FPA
        st      EA, vCA
        st      EA, vA
        ld      EA, FPA+2
        st      EA, vCA+2       ; CA=X*0.0458
        st      EA, vA+2        ; A=CA
        ld      EA, vY
        jsr     ffpFlti
        ld      P3, =kCB
        jsr     ffpMul
        ld      EA, FPA
        st      EA, vCB
        st      EA, vB
        ld      EA, FPA+2
        st      EA, vCB+2       ; CB=Y*0.08333
        st      EA, vB+2        ; B=CB
        ld      A, =0
        st      A, vI           ; I=0
        ld      EA, vB
        st      EA, FPA
        ld      EA, vB+2
        st      EA, FPA+2
loop_i:                         ; FPA=B
        ld      P3, =vB
        jsr     ffpMul
        ld      EA, FPA
        st      EA, vQ
        ld      EA, FPA+2
        st      EA, vQ+2        ; Q=B*B
        ld      EA, vA
        st      EA, FPA
        ld      EA, vA+2
        st      EA, FPA+2
        ld      P3, =vA
        jsr     ffpMul          ; A*A
        ld      P3, =vQ
        jsr     ffpSub          ; A*A-B*B
        ld      P3, =vCA
        jsr     ffpAdd
        ld      EA, FPA
        st      EA, vT
        ld      EA, FPA+2
        st      EA, vT+2        ; T=A*A-B*B+CA
        ld      EA, vA
        st      EA, FPA
        ld      EA, vA+2
        st      EA, FPA+2
        ld      P3, =vB
        jsr     ffpMul          ; A*B
        ld      P3, =FPA
        jsr     ffpAdd          ; 2*A*B
        ld      P3, =vCB
        jsr     ffpAdd
        ld      EA, FPA
        st      EA, vB
        ld      EA, FPA+2
        st      EA, vB+2        ; B=2*A*B+CB
        ld      EA, vT
        st      EA, vA
        ld      EA, vT+2
        st      EA, vA+2        ; A=T
        ld      P3, =vB
        jsr     ffpMul
        ld      EA, FPA
        st      EA, vQ
        ld      EA, FPA+2
        st      EA, vQ+2        ; Q=B*B
        ld      EA, vA
        st      EA, FPA
        ld      EA, vA+2
        st      EA, FPA+2
        ld      P3, =vA
        jsr     ffpMul          ; A*A
        ld      P3, =vQ
        jsr     ffpAdd          ; A*A+B*B
        ld      P3, =k4
        jsr     ffpCmp
        sub     A, =1
        bz      print_i         ; if A*A+B*B>4
        ild     A, vI           ; I+=1
        sub     A, =16
        bp      print_space     ; if I>=16
        ld      EA, vB
        st      EA, FPA
        ld      EA, vB+2
        st      EA, FPA+2
        jmp     loop_i
print_i:
        ld      A, vI
        sub     A, =10
        bp      print_i2        ; if I>=10
        add     A, =10+'0'-'A'
print_i2:
        add     A, ='A'
        bra     print_char
print_space:
        ld      A, =' '
print_char:
        jsr     putchar
        jsr     getchar
        bz      next_x          ; no char
        ld      A, E
        bnz     next_x          ; not NUL
        call    15              ; halt to system
next_x:
        ld      EA, vX
        add     EA, =1
        st      EA, vX          ; X+=1
        sub     EA, =30
        xch     A, E
        bp      next_y          ; if X>=30
        jmp     loop_x
next_y:
        jsr     newline
        ld      EA, vY
        add     EA, =1
        st      EA, vY          ; Y+=1
        sub     EA, =13
        xch     A, E
        bp      fmandel_end     ; if Y>=13
        jmp     loop_y
fmandel_end:
        ret
