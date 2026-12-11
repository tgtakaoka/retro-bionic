;;; -*- mode: asm; mode: flyspell-prog; -*-

;;; samples/arith/fmandel.c in Motorola's Fast Floating Point by the
;;; MC68343 firmware: D7 is the result and the first operand, D6 the
;;; second; the calls clobber D3-D5. A NUL from the console halts to
;;; system.
kCA:    equ     $BB98C83C       ; 0.0458
kCB:    equ     $AAA8EB3D       ; 0.08333
k4:     equ     $80000043       ; 4.0

fmandel:
        move.w  #-12,(vY).w     ; Y=-12
loop_y:
        move.w  #-49,(vX).w     ; X=-49
loop_x:
        move.w  (vX).w,d7
        ext.l   d7
        bsr.w   FFPIFP          ; D7=X
        move.l  #kCA,d6
        bsr.w   FFPMUL2         ; D7=X*0.0458
        move.l  d7,(vCA).w      ; CA=X*0.0458
        move.l  d7,(vA).w       ; A=CA
        move.w  (vY).w,d7
        ext.l   d7
        bsr.w   FFPIFP          ; D7=Y
        move.l  #kCB,d6
        bsr.w   FFPMUL2         ; D7=Y*0.08333
        move.l  d7,(vCB).w      ; CB=Y*0.08333
        move.l  d7,(vB).w       ; B=CB
        clr.w   (vI).w          ; I=0
loop_i:
        move.l  (vB).w,d7
        move.l  d7,d6
        bsr.w   FFPMUL2
        move.l  d7,d2           ; D2=B*B
        move.l  (vA).w,d7
        move.l  d7,d6
        bsr.w   FFPMUL2         ; D7=A*A
        move.l  d2,d6
        bsr.w   FFPSUB          ; D7=A*A-B*B
        move.l  (vCA).w,d6
        bsr.w   FFPADD
        move.l  d7,d2           ; D2=A*A-B*B+CA
        move.l  (vA).w,d7
        move.l  (vB).w,d6
        bsr.w   FFPMUL2         ; D7=A*B
        move.l  d7,d6
        bsr.w   FFPADD          ; D7=2*A*B
        move.l  (vCB).w,d6
        bsr.w   FFPADD          ; D7=2*A*B+CB
        move.l  d7,(vB).w       ; B=2*A*B+CB
        move.l  d2,(vA).w       ; A=A*A-B*B+CA
        move.l  d7,d6
        bsr.w   FFPMUL2
        move.l  d7,d2           ; D2=B*B
        move.l  (vA).w,d7
        move.l  d7,d6
        bsr.w   FFPMUL2         ; D7=A*A
        move.l  d2,d6
        bsr.w   FFPADD          ; D7=A*A+B*B
        move.l  #k4,d6
        bsr.w   FFPCMP
        bgt.s   print_i         ; if 4<A*A+B*B
        addq.w  #1,(vI).w       ; I+=1
        cmpi.w  #16,(vI).w
        bge.s   print_space
        bra.w   loop_i          ; if I<16
print_space:
        move.b  #' ',d0
        bra.s   print_char
print_i:
        move.w  (vI).w,d0
        sub.w   #10,d0
        bpl.s   print_i2        ; if I>=10
        add.w   #10+'0',d0
        bra.s   print_char
print_i2:
        add.w   #'A',d0
print_char:
        bsr.w   putchar
        bsr.w   getchar
        bcc.s   next_x          ; no char
        tst.b   d0
        bne.s   next_x          ; not NUL
        illegal                 ; halt to system
next_x:
        addq.w  #1,(vX).w       ; X+=1
        cmpi.w  #30,(vX).w
        bge.s   next_y
        bra.w   loop_x          ; if X<30
next_y:
        bsr.w   newline
        addq.w  #1,(vY).w       ; Y+=1
        cmpi.w  #13,(vY).w
        bge.s   fmandel_end
        bra.w   loop_y          ; if Y<13
fmandel_end:
        rts
