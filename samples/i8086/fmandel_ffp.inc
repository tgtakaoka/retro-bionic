;;; -*- mode: asm; mode: flyspell-prog; -*-

;;; samples/arith/fmandel.c in single precision by calls to our own
;;; fast floating point firmware (ffp.asm), in the order of
;;; ../mc68000's calls to MC68343 FFP: 2*A*B is A*B added to itself.
;;; A is DX:AX and B CX:BX, each float a dword, the low word first. A
;;; NUL from the console halts the CPU.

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
        mov     ax, [vX]
        call    ffpFlti
        mov     cx, 3D3BH
        mov     bx, 98C8H       ; 0.0458
        call    ffpMul
        mov     [vCA], ax
        mov     [vCA+2], dx     ; CA=X*0.0458
        mov     [vA], ax
        mov     [vA+2], dx      ; A=CA
        mov     ax, [vY]
        call    ffpFlti
        mov     cx, 3DAAH
        mov     bx, 0A8EBH      ; 0.08333
        call    ffpMul
        mov     [vCB], ax
        mov     [vCB+2], dx     ; CB=Y*0.08333
        mov     [vB], ax
        mov     [vB+2], dx      ; B=CB
        mov     word ptr [vI], 0 ; I=0
fmandel_i:
        mov     bx, vA
        call    fp_sqr
        mov     [vP], ax
        mov     [vP+2], dx      ; P=A*A
        mov     bx, vB
        call    fp_sqr          ; B*B
        mov     bx, ax
        mov     cx, dx
        mov     ax, [vP]
        mov     dx, [vP+2]
        call    ffpSub          ; A*A-B*B
        mov     bx, [vCA]
        mov     cx, [vCA+2]
        call    ffpAdd
        mov     [vT], ax
        mov     [vT+2], dx      ; T=A*A-B*B+CA
        mov     ax, [vA]
        mov     dx, [vA+2]
        mov     bx, [vB]
        mov     cx, [vB+2]
        call    ffpMul          ; A*B
        mov     bx, ax
        mov     cx, dx
        call    ffpAdd          ; 2*A*B
        mov     bx, [vCB]
        mov     cx, [vCB+2]
        call    ffpAdd
        mov     [vB], ax
        mov     [vB+2], dx      ; B=2*A*B+CB
        mov     ax, [vT]
        mov     [vA], ax
        mov     ax, [vT+2]
        mov     [vA+2], ax      ; A=T
        mov     bx, vA
        call    fp_sqr
        mov     [vP], ax
        mov     [vP+2], dx      ; P=A*A
        mov     bx, vB
        call    fp_sqr          ; B*B
        mov     bx, [vP]
        mov     cx, [vP+2]
        call    ffpAdd          ; A*A+B*B
        xor     bx, bx
        mov     cx, 4080H       ; 4.0
        call    ffpCmp
        jg      fmandel_print_i ; if A*A+B*B>4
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
;;; Square a variable
;;; @param BX variable
;;; @return DX:AX its square
fp_sqr:
        mov     ax, [bx]
        mov     dx, [bx+2]
        mov     bx, ax
        mov     cx, dx
        jmp     ffpMul
