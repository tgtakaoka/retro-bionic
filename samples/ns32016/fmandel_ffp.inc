;;; -*- mode: asm; mode: flyspell-prog; -*-
;;; samples/arith/fmandel.c in float, by calls to our own fast floating
;;; point, ffp.inc, through the jump table of ffp_entry.inc. The calls
;;; keep R6 and R7: A is in R6, B in R7, the rest in the frame.
vCA:    equ     -4
vCB:    equ     -8
vT:     equ     -12
vI:     equ     -16
vX:     equ     -20
vY:     equ     -24

;;; Print one 79x25 frame of the Mandelbrot set in float: each point is
;;; its escape iteration in hex, or a space if it does not escape in 16.
;;; Halts to system when NUL is received.
fmandel:
        enter   [r6,r7], 24
        movd    -12, vY(fp)     ; Y=-12
fmandel_y:
        movd    -49, vX(fp)     ; X=-49
fmandel_x:
        movd    vX(fp), r0
        bsr     FLTI
        movd    kCA, r1
        bsr     FMUL
        movd    r0, vCA(fp)     ; CA=X*0.0458
        movd    r0, r6          ; A=CA
        movd    vY(fp), r0
        bsr     FLTI
        movd    kCB, r1
        bsr     FMUL
        movd    r0, vCB(fp)     ; CB=Y*0.08333
        movd    r0, r7          ; B=CB
        movqd   0, vI(fp)       ; I=0
fmandel_i:
        movd    r7, r0
        movd    r7, r1
        bsr     FMUL
        movd    r0, vT(fp)      ; T=B*B
        movd    r6, r0
        movd    r6, r1
        bsr     FMUL            ; A*A
        movd    vT(fp), r1
        bsr     FSUB            ; A*A-B*B
        movd    vCA(fp), r1
        bsr     FADD
        movd    r0, vT(fp)      ; T=A*A-B*B+CA
        movd    r6, r0
        movd    r7, r1
        bsr     FMUL            ; A*B
        movd    r0, r1
        bsr     FADD            ; 2*A*B
        movd    vCB(fp), r1
        bsr     FADD
        movd    r0, r7          ; B=2*A*B+CB
        movd    vT(fp), r6      ; A=T
        movd    r0, r1
        bsr     FMUL
        movd    r0, vT(fp)      ; T=B*B
        movd    r6, r0
        movd    r6, r1
        bsr     FMUL            ; A*A
        movd    vT(fp), r1
        bsr     FADD            ; A*A+B*B
        movd    k4, r1
        bsr     FCMP
        bgt     print_i         ; if A*A+B*B>4
        addqd   1, vI(fp)       ; I+=1
        cmpd    vI(fp), 16
        blt     fmandel_i       ; if I<16
        movb    ' ', r0
        br      print_char
print_i:
        movd    vI(fp), r0
        cmpd    r0, 10
        blt     print_digit
        addd    'A'-'0'-10, r0
print_digit:
        addd    '0', r0
print_char:
        bsr     putchar
        bsr     getchar
        bfc     next_x          ; no char
        cmpqb   0, r0
        bne     next_x          ; not NUL
halt_to_system:
        bpt
next_x:
        addqd   1, vX(fp)       ; X+=1
        cmpd    vX(fp), 30
        blt     fmandel_x       ; if X<30
        bsr     newline
        addqd   1, vY(fp)       ; Y+=1
        cmpd    vY(fp), 13
        blt     fmandel_y       ; if Y<13
        exit    [r6,r7]
        ret     0

;;; 0.0458, 0.08333 and 4.0 in float
kCA:    equ     0x3D3B98C8
kCB:    equ     0x3DAAA8EB
k4:     equ     0x40800000
