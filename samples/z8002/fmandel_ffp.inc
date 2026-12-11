;;; -*- mode: asm; mode: flyspell-prog; -*-
;;; samples/arith/fmandel.c in float, by calls to our own fast floating
;;; point, ffp.inc, through the jump table of ffp_entry.inc. The calls
;;; keep R8-R15: A is in RR8, B in RR10 and CA in RR12.

;;; Print one 79x25 frame of the Mandelbrot set in float: each point is
;;; its escape iteration in hex, or a space if it does not escape in 16.
;;; Exits to the debugger when NUL is received.
fmandel:
        ld      r1, #-12
        ld      vY, r1          ; Y=-12
fmandel_y:
        ld      r1, #-49
        ld      vX, r1          ; X=-49
fmandel_x:
        ld      r1, vX
        call    FLTI
        ldl     rr2, #kCA
        call    FMUL
        ldl     rr12, rr0       ; CA=X*0.0458
        ldl     rr8, rr0        ; A=CA
        ld      r1, vY
        call    FLTI
        ldl     rr2, #kCB
        call    FMUL
        ldl     vCB, rr0        ; CB=Y*0.08333
        ldl     rr10, rr0       ; B=CB
        clr     vI              ; I=0
fmandel_i:
        ldl     rr0, rr10
        ldl     rr2, rr10
        call    FMUL
        ldl     vT, rr0         ; T=B*B
        ldl     rr0, rr8
        ldl     rr2, rr8
        call    FMUL            ; A*A
        ldl     rr2, vT
        call    FSUB            ; A*A-B*B
        ldl     rr2, rr12
        call    FADD
        ldl     vT, rr0         ; T=A*A-B*B+CA
        ldl     rr0, rr8
        ldl     rr2, rr10
        call    FMUL            ; A*B
        ldl     rr2, rr0
        call    FADD            ; 2*A*B
        ldl     rr2, vCB
        call    FADD
        ldl     rr10, rr0       ; B=2*A*B+CB
        ldl     rr8, vT         ; A=T
        ldl     rr2, rr0
        call    FMUL
        ldl     vT, rr0         ; T=B*B
        ldl     rr0, rr8
        ldl     rr2, rr8
        call    FMUL            ; A*A
        ldl     rr2, vT
        call    FADD            ; A*A+B*B
        ldl     rr2, #k4
        call    FCMP
        jr      gt, print_i     ; if A*A+B*B>4
        inc     vI, #1          ; I+=1
        ld      r1, vI
        cp      r1, #16
        jr      lt, fmandel_i   ; if I<16
        ldb     rl0, #' '
        jr      print_char
print_i:
        ld      r1, vI
        ldb     rl0, rl1
        cpb     rl0, #10
        jr      lt, print_digit
        addb    rl0, #'A'-'0'-10
print_digit:
        addb    rl0, #'0'
print_char:
        sc      #SC_PUTCHAR

        sc      #SC_GETCHAR
        jr      nc, next_x
        testb   rl0
        jr      nz, next_x
halt_to_system:
        sc      #SC_EXIT

next_x:
        inc     vX, #1          ; X+=1
        ld      r1, vX
        cp      r1, #30
        jp      lt, fmandel_x   ; if X<30
        sc      #SC_NEWLINE
        inc     vY, #1          ; Y+=1
        ld      r1, vY
        cp      r1, #13
        jp      lt, fmandel_y   ; if Y<13
        ret

;;; 0.0458, 0.08333 and 4.0 in float
kCA:    equ     3D3B98C8H
kCB:    equ     3DAAA8EBH
k4:     equ     40800000H

;;; workspace, in the data area DATA: floats, then words
vCB:    equ     DATA+00H
vT:     equ     DATA+04H
vY:     equ     DATA+08H
vX:     equ     DATA+0AH
vI:     equ     DATA+0CH
