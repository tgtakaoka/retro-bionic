*** -*- mode: asm; mode: flyspell-prog; -*-

*** samples/arith/fmandel.c in single precision by calls to our own
*** fast floating point firmware (ffp.asm), in the order of
*** ../mc68000's calls to MC68343 FFP: 2*A*B is A*B added to itself.
*** Each call takes A in R0:R1 and B where X1 points, and may change
*** X1, so X1 is set before each. A NUL from the console halts to
*** system.

fmandel:
        mvi     R0, hi(-12)
        bswp    R0, R0
        mvi     R0, lo(-12)
        st      R0, vY          Y=-12
loop_y:
        mvi     R0, hi(-49)
        bswp    R0, R0
        mvi     R0, lo(-49)
        st      R0, vX          X=-49
loop_x:
        l       R0, vX
        bal     (ffpFlti)
        eor     X1, X1
        mvi     X1, kCA
        bal     (ffpMul)
        st      R0, vCA
        st      R1, vCA+1       CA=X*0.0458
        st      R0, vA
        st      R1, vA+1        A=CA
        l       R0, vY
        bal     (ffpFlti)
        eor     X1, X1
        mvi     X1, kCB
        bal     (ffpMul)
        st      R0, vCB
        st      R1, vCB+1       CB=Y*0.08333
        st      R0, vB
        st      R1, vB+1        B=CB
        eor     R0, R0
        st      R0, vI          I=0
loop_i:
        l       R0, vB
        l       R1, vB+1
        eor     X1, X1
        mvi     X1, vB
        bal     (ffpMul)
        st      R0, vT
        st      R1, vT+1        T=B*B
        l       R0, vA
        l       R1, vA+1
        eor     X1, X1
        mvi     X1, vA
        bal     (ffpMul)        A*A
        eor     X1, X1
        mvi     X1, vT
        bal     (ffpSub)        A*A-B*B
        eor     X1, X1
        mvi     X1, vCA
        bal     (ffpAdd)
        st      R0, vT
        st      R1, vT+1        T=A*A-B*B+CA
        l       R0, vA
        l       R1, vA+1
        eor     X1, X1
        mvi     X1, vB
        bal     (ffpMul)
        st      R0, vU
        st      R1, vU+1        U=A*B
        eor     X1, X1
        mvi     X1, vU
        bal     (ffpAdd)        2*A*B
        eor     X1, X1
        mvi     X1, vCB
        bal     (ffpAdd)
        st      R0, vB
        st      R1, vB+1        B=2*A*B+CB
        l       R0, vT
        l       R1, vT+1
        st      R0, vA
        st      R1, vA+1        A=T
        l       R0, vB
        l       R1, vB+1
        eor     X1, X1
        mvi     X1, vB
        bal     (ffpMul)
        st      R0, vU
        st      R1, vU+1        U=B*B
        l       R0, vA
        l       R1, vA+1
        eor     X1, X1
        mvi     X1, vA
        bal     (ffpMul)        A*A
        eor     X1, X1
        mvi     X1, vU
        bal     (ffpAdd)        A*A+B*B
        eor     X1, X1
        mvi     X1, k4
        bal     (ffpCmp)
        mv      R2, R2, mz      skip if A*A+B*B<=4
        b       print_i         if 4<A*A+B*B
        l       R0, vI
        ai      R0, 1
        st      R0, vI
        mvi     R2, 16
        cb      R0, R2, lpz     skip if I>=16
        b       (I_loop_i)      if I<16
        mvi     R0, ' '
        b       print_char
print_i:
        l       R0, vI
        mvi     R1, 10
        cb      R0, R1, lpz     skip if I>=10
        b       print_dec
        mvi     R1, 'A'
        si      R0, 10, skp
print_dec:
        mvi     R1, '0'
        a       R0, R1
print_char:
        bal     (I_putchar)
        bal     (I_getchar)
        or      R0, R0, enz     skip if E=1
        b       next_x
        or      R0, R0, nz      skip if R0!=0
        h                       halt to system on NUL
next_x:
        l       R0, vX
        ai      R0, 1
        st      R0, vX
        eor     R2, R2
        mvi     R2, 30
        c       R0, R2, pz      skip if X>=30
        b       (I_loop_x)      if X<30
next_y:
        bal     (I_newline)
        l       R0, vY
        ai      R0, 1
        st      R0, vY
        eor     R2, R2
        mvi     R2, 13
        c       R0, R2, pz      skip if Y>=13
        b       (I_loop_y)      if Y<13
        ret

I_loop_i:       dc      loop_i
I_loop_x:       dc      loop_x
I_loop_y:       dc      loop_y
