;;; -*- mode: asm; mode: flyspell-prog; -*-

;;; samples/arith/fmandel.c in single precision by Intel's FPAL: BC
;;; points to the floating-point record, whose accumulator FLOAD loads
;;; from and FSTOR stores to DE; FADD, FSUB, FMUL and FCMPR take their
;;; second operand at DE. A NUL from the console halts.
kCA:    dw      98C8H, 3D3BH    ; 0.0458
kCB:    dw      0A8EBH, 3DAAH   ; 0.08333
k4:     dw      0000H, 4080H    ; 4.0

STATUS_G:       equ     40H     ; FCMPR: accumulator > operand

fmandel:
        mvi     A, -12
        sta     vY              ; Y=-12
loop_y:
        mvi     A, -49
        sta     vX              ; X=-49
loop_x:
        lxi     B, fpr
        lda     vX
        call    int32
        call    FLTDS           ; X
        lxi     D, kCA
        call    FMUL            ; X*0.0458
        lxi     D, vCA
        call    FSTOR           ; CA=X*0.0458
        lxi     D, vA
        call    FSTOR           ; A=CA
        lda     vY
        call    int32
        call    FLTDS           ; Y
        lxi     D, kCB
        call    FMUL            ; Y*0.08333
        lxi     D, vCB
        call    FSTOR           ; CB=Y*0.08333
        lxi     D, vB
        call    FSTOR           ; B=CB
        xra     A
        sta     vI              ; I=0
loop_i:
        lxi     D, vB
        call    FLOAD
        call    FMUL
        lxi     D, vQ
        call    FSTOR           ; Q=B*B
        lxi     D, vA
        call    FLOAD
        call    FMUL            ; A*A
        lxi     D, vQ
        call    FSUB            ; A*A-B*B
        lxi     D, vCA
        call    FADD
        lxi     D, vP
        call    FSTOR           ; P=A*A-B*B+CA
        lxi     D, vA
        call    FLOAD
        lxi     D, vB
        call    FMUL
        lxi     D, vQ
        call    FSTOR           ; Q=A*B
        call    FADD            ; 2*A*B
        lxi     D, vCB
        call    FADD
        lxi     D, vB
        call    FSTOR           ; B=2*A*B+CB
        lhld    vP
        shld    vA
        lhld    vP+2
        shld    vA+2            ; A=A*A-B*B+CA
        call    FLOAD
        call    FMUL
        lxi     D, vQ
        call    FSTOR           ; Q=B*B
        lxi     D, vA
        call    FLOAD
        call    FMUL            ; A*A
        lxi     D, vQ
        call    FADD            ; A*A+B*B
        lxi     D, k4
        call    FCMPR
        ani     STATUS_G
        jnz     print_i         ; if 4<A*A+B*B
        lxi     H, vI
        inr     M               ; I+=1
        mov     A, M
        cpi     16
        jc      loop_i          ; if I<16
        mvi     A, ' '
        jmp     print_char
print_i:
        lda     vI
        cpi     10
        jc      print_dec       ; if I<10
        adi     'A'-'0'-10
print_dec:
        adi     '0'
print_char:
        call    putchar
        call    getchar
        jnc     next_x
        ora     A
        jnz     next_x
        jmp     halt_to_system
next_x:
        lxi     H, vX
        inr     M               ; X+=1
        mov     A, M
        cpi     30
        jnz     loop_x          ; if X<30
        call    newline
        lxi     H, vY
        inr     M               ; Y+=1
        mov     A, M
        cpi     13
        jnz     loop_y          ; if Y<13
        ret

;;; Sign extend A into vN, the 32-bit integer FLTDS converts
;;; @param A 8-bit integer
;;; @return DE vN
;;; @clobber A HL
int32:
        lxi     D, vN
        lxi     H, 0
        ora     A
        jp      int32_plus
        dcx     H               ; HL=-1
int32_plus:
        shld    vN+2
        mov     L, A
        shld    vN
        ret
