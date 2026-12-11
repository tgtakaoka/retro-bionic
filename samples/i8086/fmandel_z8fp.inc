;;; -*- mode: asm; mode: flyspell-prog; -*-

;;; samples/arith/fmandel.c in IEEE single precision by calls to the
;;; 8086 port of Zilog's Z8 floating point library (z8fp_i8086.inc),
;;; as ../z86/fmandel.inc calls the Z8's. The library takes every
;;; register; operand A is DX:SI and B BX:DI, each float a dword, the
;;; low word first. A NUL from the console halts the CPU.

        align   2
;;; 32-bit float variables
vCA:    ds      4
vCB:    ds      4
vA:     ds      4
vB:     ds      4
vP:     ds      4
vT:     ds      4
;;; 16-bit integer variables
vY:     ds      2
vX:     ds      2
vI:     ds      2

fmandel:
        mov     word ptr [vY], -12 ; Y=-12
fmandel_y:
        mov     word ptr [vX], -49 ; X=-49
fmandel_x:
        mov     si, [vX]
        call    fp_flt
        mov     bx, 3D3BH
        mov     di, 98C8H       ; 0.0458
        call    z8fpMul
        mov     [vCA], si
        mov     [vCA+2], dx     ; CA=X*0.0458
        mov     [vA], si
        mov     [vA+2], dx      ; A=CA
        mov     si, [vY]
        call    fp_flt
        mov     bx, 3DAAH
        mov     di, 0A8EBH      ; 0.08333
        call    z8fpMul
        mov     [vCB], si
        mov     [vCB+2], dx     ; CB=Y*0.08333
        mov     [vB], si
        mov     [vB+2], dx      ; B=CB
        mov     word ptr [vI], 0 ; I=0
fmandel_i:
        mov     bx, vA
        call    fp_sqr
        mov     [vP], si
        mov     [vP+2], dx      ; P=A*A
        mov     bx, vB
        call    fp_sqr          ; Q=B*B
        mov     di, si
        mov     bx, dx
        mov     si, [vP]
        mov     dx, [vP+2]
        call    z8fpSub         ; A*A-B*B
        mov     di, [vCA]
        mov     bx, [vCA+2]
        call    z8fpAdd
        mov     [vT], si
        mov     [vT+2], dx      ; T=A*A-B*B+CA
        mov     si, [vA]
        mov     dx, [vA+2]
        mov     bx, 4000H
        mov     di, 0           ; 2.0
        call    z8fpMul         ; 2*A
        mov     di, [vB]
        mov     bx, [vB+2]
        call    z8fpMul         ; 2*A*B
        mov     di, [vCB]
        mov     bx, [vCB+2]
        call    z8fpAdd
        mov     [vB], si
        mov     [vB+2], dx      ; B=2*A*B+CB
        mov     ax, [vT]
        mov     [vA], ax
        mov     ax, [vT+2]
        mov     [vA+2], ax      ; A=T
        mov     bx, vA
        call    fp_sqr
        mov     [vP], si
        mov     [vP+2], dx      ; P=A*A
        mov     bx, vB
        call    fp_sqr          ; Q=B*B
        mov     di, si
        mov     bx, dx
        mov     si, [vP]
        mov     dx, [vP+2]
        call    z8fpAdd         ; A*A+B*B
        ;; Positive floats order as unsigned integers: compare with 4.0
        test    dh, 80H
        jnz     fmandel_next_i  ; negative
        cmp     dx, 4080H
        ja      fmandel_print_i ; if A*A+B*B>4
        jb      fmandel_next_i
        or      si, si
        jnz     fmandel_print_i
fmandel_next_i:
        inc     word ptr [vI]   ; I+=1
        cmp     word ptr [vI], 16
        jae     fmandel_print_space
        jmp     fmandel_i       ; if I<16
fmandel_print_space:
        mov     al, ' '
        jmp     fmandel_print_char
fmandel_print_i:
        mov     bx, [vI]
        mov     al, [bx+fmandel_table]
fmandel_print_char:
        call    putchar
        call    getchar
        jnc     fmandel_next_x  ; no input
        or      al, al
        jnz     fmandel_next_x
        hlt                     ; NUL received
fmandel_next_x:
        inc     word ptr [vX]   ; X+=1
        cmp     word ptr [vX], 30
        je      fmandel_next_y
        jmp     fmandel_x       ; if X<30
fmandel_next_y:
        call    newline
        inc     word ptr [vY]   ; Y+=1
        cmp     word ptr [vY], 13
        je      fmandel_end
        jmp     fmandel_y       ; if Y<13
fmandel_end:
        ret

fmandel_table:
        db      '0123456789ABCDEF'

        align   2
;;; Integer to float. z8fpFlo takes a sign and a 15-bit magnitude.
;;; @param SI integer
;;; @return DX:SI float
fp_flt:
        or      si, si
        jns     fp_flt_pos
        neg     si              ; magnitude
        or      si, 8000H       ; sign
fp_flt_pos:
        jmp     z8fpFlo

        align   2
;;; Square a variable
;;; @param BX variable
;;; @return DX:SI its square
fp_sqr:
        mov     si, [bx]
        mov     dx, [bx+2]
        mov     di, si
        mov     bx, dx
        jmp     z8fpMul
