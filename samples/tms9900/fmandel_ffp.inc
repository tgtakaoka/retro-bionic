*** -*- mode: asm; mode: flyspell-prog; -*-
*** samples/arith/fmandel.c in float, by calls to our own fast floating
*** point, ffp.inc, through the jump table of ffp_entry.inc. The calls
*** keep R12-R15: A is in R12:R13 and B in R14:R15.

*** Print one 79x25 frame of the Mandelbrot set in float: each point is
*** its escape iteration in hex, or a space if it does not escape in 16.
*** Halts to system when NUL is received.
fmandel:
        dect    R10
        mov     R11, *R10       Push return address
        li      R0, -12
        mov     R0, @vY         Y=-12
fmandel_y:
        li      R0, -49
        mov     R0, @vX         X=-49
fmandel_x:
        mov     @vX, R1
        bl      @FLTI
        li      R2, kCA_hi
        li      R3, kCA_lo
        bl      @FMUL
        mov     R0, @vCA
        mov     R1, @vCA+2      CA=X*0.0458
        mov     R0, R12
        mov     R1, R13         A=CA
        mov     @vY, R1
        bl      @FLTI
        li      R2, kCB_hi
        li      R3, kCB_lo
        bl      @FMUL
        mov     R0, @vCB
        mov     R1, @vCB+2      CB=Y*0.08333
        mov     R0, R14
        mov     R1, R15         B=CB
        clr     @vI             I=0
fmandel_i:
        mov     R14, R0
        mov     R15, R1
        mov     R14, R2
        mov     R15, R3
        bl      @FMUL
        mov     R0, @vT
        mov     R1, @vT+2       T=B*B
        mov     R12, R0
        mov     R13, R1
        mov     R12, R2
        mov     R13, R3
        bl      @FMUL           A*A
        mov     @vT, R2
        mov     @vT+2, R3
        bl      @FSUB           A*A-B*B
        mov     @vCA, R2
        mov     @vCA+2, R3
        bl      @FADD
        mov     R0, @vT
        mov     R1, @vT+2       T=A*A-B*B+CA
        mov     R12, R0
        mov     R13, R1
        mov     R14, R2
        mov     R15, R3
        bl      @FMUL           A*B
        mov     R0, R2
        mov     R1, R3
        bl      @FADD           2*A*B
        mov     @vCB, R2
        mov     @vCB+2, R3
        bl      @FADD
        mov     R0, R14
        mov     R1, R15         B=2*A*B+CB
        mov     @vT, R12
        mov     @vT+2, R13      A=T
        mov     R0, R2
        mov     R1, R3
        bl      @FMUL
        mov     R0, @vT
        mov     R1, @vT+2       T=B*B
        mov     R12, R0
        mov     R13, R1
        mov     R12, R2
        mov     R13, R3
        bl      @FMUL           A*A
        mov     @vT, R2
        mov     @vT+2, R3
        bl      @FADD           A*A+B*B
        li      R2, k4_hi
        clr     R3
        bl      @FCMP
        jgt     print_i         if A*A+B*B>4
        inc     @vI             I+=1
        mov     @vI, R0
        ci      R0, 16
        jhe     print_space
        b       @fmandel_i      if I<16
print_space:
        li      R0, hibyte(' ')
        jmp     print_char
print_table:
        data    '01'
        data    '23'
        data    '45'
        data    '67'
        data    '89'
        data    'AB'
        data    'CD'
        data    'EF'
print_i:
        mov     @vI, R1
        movb    @print_table(R1), R0
print_char:
        bl      @putchar

        bl      @getchar
        jnc     next_x
        soc     R0, R0          test R0
        jne     next_x
        xop     R15,15          halt to system
next_x:
        inc     @vX             X+=1
        mov     @vX, R0
        ci      R0, 30
        jeq     next_y
        b       @fmandel_x      if X<30
next_y:
        bl      @newline
        inc     @vY             Y+=1
        mov     @vY, R0
        ci      R0, 13
        jeq     fmandel_end
        b       @fmandel_y      if Y<13
fmandel_end:
        mov     *R10+, R11      Pop return address
        rt

*** 0.0458, 0.08333 and 4.0 in float
kCA_hi: equ     >3D3B
kCA_lo: equ     >98C8
kCB_hi: equ     >3DAA
kCB_lo: equ     >A8EB
k4_hi:  equ     >4080

*** Floats, then words
vCA:    bss     4
vCB:    bss     4
vT:     bss     4
vY:     bss     2
vX:     bss     2
vI:     bss     2
