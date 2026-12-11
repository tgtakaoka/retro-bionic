;;; -*- mode: asm; mode: flyspell-prog; -*-

;;; samples/arith/fmandel.c in single precision by Intel's FPAL, which
;;; scripts/conv86.py translates to the 8086, called as
;;; ../i8080/fmandel.inc calls the 8080's: CX points to the
;;; floating-point record, whose accumulator FLOAD loads from and FSTOR
;;; stores to DX; FADD, FSUB, FMUL and FCMPR take their second operand at
;;; DX. A NUL from the console halts the CPU.
        align   2
kCA:    dw      98C8H, 3D3BH    ; 0.0458
kCB:    dw      0A8EBH, 3DAAH   ; 0.08333
k4:     dw      0000H, 4080H    ; 4.0
fpr:    ds      18              ; FPAL's floating-point record
vCA:    ds      4               ; the variables, low byte first
vCB:    ds      4
vA:     ds      4
vB:     ds      4
vP:     ds      4
vQ:     ds      4
vN:     ds      4               ; the 32-bit integer of FLTDS
vY:     ds      1
vX:     ds      1
vI:     ds      1

STATUS_G:       equ     40H     ; FCMPR: accumulator > operand

        align   2
fmandel:
        mov     byte ptr [vY], -12 ; Y=-12
fmandel_y:
        mov     byte ptr [vX], -49 ; X=-49
fmandel_x:
        mov     cx, fpr
        mov     al, [vX]
        call    int32
        call    FLTDS           ; X
        mov     dx, kCA
        call    FMUL            ; X*0.0458
        mov     dx, vCA
        call    FSTOR           ; CA=X*0.0458
        mov     dx, vA
        call    FSTOR           ; A=CA
        mov     al, [vY]
        call    int32
        call    FLTDS           ; Y
        mov     dx, kCB
        call    FMUL            ; Y*0.08333
        mov     dx, vCB
        call    FSTOR           ; CB=Y*0.08333
        mov     dx, vB
        call    FSTOR           ; B=CB
        mov     byte ptr [vI], 0 ; I=0
fmandel_i:
        mov     dx, vB
        call    FLOAD
        call    FMUL
        mov     dx, vQ
        call    FSTOR           ; Q=B*B
        mov     dx, vA
        call    FLOAD
        call    FMUL            ; A*A
        mov     dx, vQ
        call    FSUB            ; A*A-B*B
        mov     dx, vCA
        call    FADD
        mov     dx, vP
        call    FSTOR           ; P=A*A-B*B+CA
        mov     dx, vA
        call    FLOAD
        mov     dx, vB
        call    FMUL
        mov     dx, vQ
        call    FSTOR           ; Q=A*B
        call    FADD            ; 2*A*B
        mov     dx, vCB
        call    FADD
        mov     dx, vB
        call    FSTOR           ; B=2*A*B+CB
        mov     ax, [vP]
        mov     [vA], ax
        mov     ax, [vP+2]
        mov     [vA+2], ax      ; A=A*A-B*B+CA
        call    FLOAD
        call    FMUL
        mov     dx, vQ
        call    FSTOR           ; Q=B*B
        mov     dx, vA
        call    FLOAD
        call    FMUL            ; A*A
        mov     dx, vQ
        call    FADD            ; A*A+B*B
        mov     dx, k4
        call    FCMPR
        and     al, STATUS_G
        jnz     fmandel_print_i ; if 4<A*A+B*B
        inc     byte ptr [vI]   ; I+=1
        cmp     byte ptr [vI], 16
        jae     fmandel_print_space
        jmp     fmandel_i       ; if I<16
fmandel_print_space:
        mov     al, ' '
        jmp     fmandel_print_char
fmandel_print_i:
        mov     bl, [vI]
        mov     bh, 0
        mov     al, [bx+fmandel_table]
fmandel_print_char:
        call    putchar
        call    getchar
        jnc     fmandel_next_x  ; no input
        or      al, al
        jnz     fmandel_next_x
        hlt                     ; NUL received
fmandel_next_x:
        inc     byte ptr [vX]   ; X+=1
        cmp     byte ptr [vX], 30
        je      fmandel_next_y
        jmp     fmandel_x       ; if X<30
fmandel_next_y:
        call    newline
        inc     byte ptr [vY]   ; Y+=1
        cmp     byte ptr [vY], 13
        je      fmandel_end
        jmp     fmandel_y       ; if Y<13
fmandel_end:
        ret

fmandel_table:
        db      '0123456789ABCDEF'

        align   2
;;; Sign extend AL into vN, the 32-bit integer FLTDS converts
;;; @param AL 8-bit integer
;;; @return DX vN
;;; @clobber AX
int32:
        mov     dx, vN
        cbw
        mov     [vN], ax
        mov     al, ah
        mov     [vN+2], ax
        ret
