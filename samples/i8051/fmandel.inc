;;; -*- mode: asm; mode: flyspell-prog; -*-

;;; samples/arith/fmandel.c in FPLIB-51's single precision by P-code run
;;; on its FP executive (fplib51_entry.inc), the floats in external
;;; memory. A NUL from the console halts to system.
fmandel:
        mov     vY, #-12        ; Y=-12
loop_y:
        mov     vX, #-49        ; X=-49
loop_x:
        mov     A, vX
        acall   set_vN
        lcall   fp_run_pc
        db      FP_RCLX, HIGH(vN), LOW(vN)
        db      FP_ENTER, 03DH, 03BH, 098H, 0C8H ; 0.0458
        db      FP_MUL
        db      FP_STOX, HIGH(vCA), LOW(vCA) ; CA=|X|*0.0458
        db      FP_RET
        mov     A, vX
        mov     DPTR, #vCA
        acall   fix_sign        ; CA=X*0.0458
        mov     A, vY
        acall   set_vN
        lcall   fp_run_pc
        db      FP_RCLX, HIGH(vN), LOW(vN)
        db      FP_ENTER, 03DH, 0AAH, 0A8H, 0EBH ; 0.08333
        db      FP_MUL
        db      FP_STOX, HIGH(vCB), LOW(vCB) ; CB=|Y|*0.08333
        db      FP_RET
        mov     A, vY
        mov     DPTR, #vCB
        acall   fix_sign        ; CB=Y*0.08333
        lcall   fp_run_pc
        db      FP_RCLX, HIGH(vCA), LOW(vCA)
        db      FP_STOX, HIGH(vA), LOW(vA) ; A=CA
        db      FP_RCLX, HIGH(vCB), LOW(vCB)
        db      FP_STOX, HIGH(vB), LOW(vB) ; B=CB
        db      FP_RET
        mov     vI, #0          ; I=0
loop_i:
        lcall   fp_run_pc
        db      FP_RCLX, HIGH(vA), LOW(vA)
        db      FP_PUSH, FP_MUL ; A*A
        db      FP_RCLX, HIGH(vB), LOW(vB)
        db      FP_PUSH, FP_MUL ; B*B
        db      FP_SUB          ; A*A-B*B
        db      FP_RCLX, HIGH(vCA), LOW(vCA)
        db      FP_ADD
        db      FP_STOX, HIGH(vT), LOW(vT) ; T=A*A-B*B+CA
        db      FP_RCLX, HIGH(vA), LOW(vA)
        db      FP_PUSH, FP_ADD ; 2*A
        db      FP_RCLX, HIGH(vB), LOW(vB)
        db      FP_MUL          ; 2*A*B
        db      FP_RCLX, HIGH(vCB), LOW(vCB)
        db      FP_ADD
        db      FP_STOX, HIGH(vB), LOW(vB) ; B=2*A*B+CB
        db      FP_RCLX, HIGH(vT), LOW(vT)
        db      FP_STOX, HIGH(vA), LOW(vA) ; A=T
        db      FP_PUSH, FP_MUL ; A*A
        db      FP_RCLX, HIGH(vB), LOW(vB)
        db      FP_PUSH, FP_MUL ; B*B
        db      FP_ADD          ; A*A+B*B
        db      FP_ENTER, 040H, 080H, 000H, 000H ; 4.0
        db      FP_SUB
        db      FP_STOX, HIGH(vD), LOW(vD) ; D=A*A+B*B-4
        db      FP_RET
        mov     DPTR, #vD
        movx    A, @DPTR
        jb      ACC.7, next_i   ; if D<0
        mov     R2, #4
test_d:
        movx    A, @DPTR
        jnz     print_i         ; if D>0, A*A+B*B>4
        inc     DPTR
        djnz    R2, test_d
next_i:
        inc     vI              ; I+=1
        mov     A, vI
        cjne    A, #16, jmp_loop_i
        sjmp    print_space
jmp_loop_i:
        ajmp    loop_i          ; if I<16
print_space:
        mov     A, #' '
        sjmp    print_char
print_i:
        mov     A, vI
        add     A, #-10
        jnc     print_dec       ; if I<10
        add     A, #'A'-('0'+10)
print_dec:
        add     A, #10+'0'
print_char:
        acall   putchar
        acall   getchar
        jnc     next_x
        jnz     next_x
        db      0A5H            ; halt to system
next_x:
        inc     vX              ; X+=1
        mov     A, vX
        jb      ACC.7, jmp_loop_x ; if X<0
        add     A, #-30
        jc      next_y
jmp_loop_x:
        ajmp    loop_x          ; if X<30
next_y:
        acall   newline
        inc     vY              ; Y+=1
        mov     A, vY
        jb      ACC.7, jmp_loop_y ; if Y<0
        add     A, #-13
        jc      fmandel_end
jmp_loop_y:
        ajmp    loop_y          ; if Y<13
fmandel_end:
        ret

;;; vN=|A| in FPLIB-51's integer form, a zero high byte
;;; @param A signed byte
;;; @clobber A DPTR
set_vN:
        jnb     ACC.7, set_vN_abs
        cpl     A
        inc     A
set_vN_abs:
        mov     DPTR, #vN+3
        movx    @DPTR, A
        clr     A
        mov     DPTR, #vN
        movx    @DPTR, A
        inc     DPTR
        movx    @DPTR, A
        inc     DPTR
        movx    @DPTR, A
        ret

;;; Negate a float when A is negative
;;; @param A signed byte
;;; @param DPTR &float, not zero when A is negative
;;; @clobber A
fix_sign:
        jnb     ACC.7, fix_sign_end
        movx    A, @DPTR
        xrl     A, #80H
        movx    @DPTR, A
fix_sign_end:
        ret
