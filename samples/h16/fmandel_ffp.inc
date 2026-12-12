;;; -*- mode: asm; mode: flyspell-prog; -*-
;;; samples/arith/fmandel.c in float, by calls to our own fast floating
;;; point, ffp.inc, through the jump table of ffp_entry.inc. The calls
;;; keep R8-R15: A is in R8, B in R9, CA in R10, CB in R11, T in R12, I
;;; in R13 and X in R14; Y is the word vY.

;;; Print one 79x25 frame of the Mandelbrot set in float: each point is
;;; its escape iteration in hex, or a space if it does not escape in 16.
;;; Halts to system when NUL is received.
fmandel:
        mov.w   #-12, @vY       ; Y=-12
fmandel_y:
        mov.w   #-49, r14       ; X=-49
fmandel_x:
        mov.w   r14, r0
        bsr     FLTI
        mov.l   #kCA, r1
        bsr     FMUL
        mov.l   r0, r10         ; CA=X*0.0458
        mov.l   r0, r8          ; A=CA
        mov.w   @vY, r0
        bsr     FLTI
        mov.l   #kCB, r1
        bsr     FMUL
        mov.l   r0, r11         ; CB=Y*0.08333
        mov.l   r0, r9          ; B=CB
        mov.b   #0, r13         ; I=0
fmandel_i:
        mov.l   r9, r0
        mov.l   r9, r1
        bsr     FMUL
        mov.l   r0, r12         ; T=B*B
        mov.l   r8, r0
        mov.l   r8, r1
        bsr     FMUL            ; A*A
        mov.l   r12, r1
        bsr     FSUB            ; A*A-B*B
        mov.l   r10, r1
        bsr     FADD
        mov.l   r0, r12         ; T=A*A-B*B+CA
        mov.l   r8, r0
        mov.l   r9, r1
        bsr     FMUL            ; A*B
        mov.l   r0, r1
        bsr     FADD            ; 2*A*B
        mov.l   r11, r1
        bsr     FADD
        mov.l   r0, r9          ; B=2*A*B+CB
        mov.l   r12, r8         ; A=T
        mov.l   r0, r1
        bsr     FMUL
        mov.l   r0, r12         ; T=B*B
        mov.l   r8, r0
        mov.l   r8, r1
        bsr     FMUL            ; A*A
        mov.l   r12, r1
        bsr     FADD            ; A*A+B*B
        mov.l   #k4, r1
        bsr     FCMP
        bgt.b   print_i         ; if A*A+B*B>4
        add.b   #1, r13         ; I+=1
        cmp.b   #16, r13
        blt.b   fmandel_i       ; if I<16
print_space:
        mov.b   #' ', r0
        bra.b   print_char
print_i:
        mov.b   r13, r0
        cmp.b   #10, r0
        bge.b   print_i2        ; if I>=10
        add.b   #'0', r0
        bra.b   print_char
print_i2:
        add.b   #'A'-10, r0
print_char:
        bsr     putchar
        bsr     getchar
        bcc.b   next_x          ; no char
        tst.b   r0
        bne.b   next_x          ; not NUL
        trapa   #15             ; halt to system
next_x:
        add.w   #1, r14         ; X+=1
        cmp.w   #30, r14
        blt     fmandel_x       ; if X<30
        bsr     newline
        add.w   #1, @vY         ; Y+=1
        cmp.w   #13, @vY
        blt     fmandel_y       ; if Y<13
        rts

;;; 0.0458, 0.08333 and 4.0 in float
kCA:    equ     $3D3B98C8
kCB:    equ     $3DAAA8EB
k4:     equ     $40800000
