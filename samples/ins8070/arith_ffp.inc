;;; -*- mode: asm; mode: flyspell-prog; -*-
;;; Call every entry of our own fast floating point, ffp.asm, on the
;;; cases of ../arith/arith_ffp.py, and print the results as the hex of
;;; their bits, which must match ../arith/arith_ffp.golden.

;;; Print every case
;;; @clobber EA T P2 P3
arith_ffp:
        ld      P3, =cases
arith_ffp_loop:
        ld      EA, 0, P3
        or      A, E
        bz      arith_ffp_exit
        push    P3
        jsr     call_case
        jsr     newline
        pop     P3
        ld      EA, P3
        add     EA, =CASE_SIZE
        ld      P3, EA
        bra     arith_ffp_loop
arith_ffp_exit:
        ret
call_case:
        ld      EA, 0, P3
        sub     EA, =1          ; RET resumes one byte after
        push    EA
        ret

;;; A case, which P3 points to: its routine below, and A and B, the low
;;; word first
CASE_A  =       2
CASE_B  =       6
CASE_SIZE =     10

case_add:
        ld      A, ='+'
        jsr     print_load
        jsr     ffpAdd
        bra     print_result
case_sub:
        ld      A, ='-'
        jsr     print_load
        jsr     ffpSub
        bra     print_result
case_mul:
        ld      A, ='*'
        jsr     print_load
        jsr     ffpMul
        bra     print_result
case_div:
        ld      A, ='/'
        jsr     print_load
        jsr     ffpDiv
print_result:                   ; " = FPA"
        jsr     print_equal
        ld      EA, FPA+2
        jsr     put_hex16
        ld      EA, FPA
        jmp     put_hex16

case_cmp:                       ; "A rel B"
        push    P3
        jsr     load_ab
        jsr     ffpCmp
        pop     P3
        bz      case_cmp_eq
        bp      case_cmp_gt
        ld      A, ='<'
        bra     print_expr
case_cmp_gt:
        ld      A, ='>'
        bra     print_expr
case_cmp_eq:
        ld      A, ='='

;;; Print "A op B"
;;; @param P3 case
;;; @param A op
;;; @clobber EA
print_expr:
        push    A
        jsr     print_a
        jsr     putspace
        pop     A
        jsr     putchar
        jsr     putspace
        ld      EA, CASE_B+2, P3
        jsr     put_hex16
        ld      EA, CASE_B, P3
        jmp     put_hex16

case_flti:                      ; "float word = result"
        ld      P2, =str_float
        jsr     puts
        ld      EA, CASE_A, P3
        jsr     put_hex16
        ld      EA, CASE_A, P3
        jsr     ffpFlti
        jmp     print_result
case_fltl:                      ; "float long = result"
        ld      P2, =str_float
        jsr     puts
        jsr     print_a
        ld      EA, CASE_A, P3
        ld      T, EA
        ld      EA, CASE_A+2, P3
        jsr     ffpFltl
        jmp     print_result
case_fixi:                      ; "int A = word"
        ld      P2, =str_int
        jsr     puts
        jsr     print_a
        jsr     load_ab
        jsr     ffpFixi
        jsr     print_equal
        jmp     put_hex16
case_fixl:                      ; "long A = long"
        ld      P2, =str_long
        jsr     puts
        jsr     print_a
        jsr     load_ab
        jsr     ffpFixl
        st      EA, FPA+2
        ld      EA, T
        st      EA, FPA
        jmp     print_result

;;; Print "A op B", and load the operands
;;; @param P3 case
;;; @param A op
;;; @return FPA A
;;; @return P3 B
;;; @clobber EA
print_load:
        jsr     print_expr
;;; Load the operands
;;; @param P3 case
;;; @return FPA A
;;; @return P3 B
;;; @clobber EA
load_ab:
        ld      EA, CASE_A, P3
        st      EA, FPA
        ld      EA, CASE_A+2, P3
        st      EA, FPA+2
        ld      EA, P3
        add     EA, =CASE_B
        ld      P3, EA
        ret

;;; Print A in hex
;;; @param P3 case
;;; @clobber EA
print_a:
        ld      EA, CASE_A+2, P3
        jsr     put_hex16
        ld      EA, CASE_A, P3
        bra     put_hex16

;;; Print " = "
print_equal:
        push    EA
        jsr     putspace
        ld      A, ='='
        jsr     putchar
        jsr     putspace
        pop     EA
        ret

;;; Print a NUL-terminated string
;;; @param P2 string
;;; @clobber A P2
puts:
        ld      A, @1, P2
        bz      puts_end
        jsr     putchar
        bra     puts
puts_end:
        ret

;;; Print uint16_t in hex
;;; @param EA value
;;; @clobber EA
put_hex16:
        push    A
        ld      A, E
        jsr     put_hex8
        pop     A
put_hex8:
        push    A
        sr      A
        sr      A
        sr      A
        sr      A
        jsr     put_hex4
        pop     A
        and     A, =X'0F
put_hex4:
        push    A
        sub     A, =10
        bp      put_hex4_alpha
        pop     A
        or      A, ='0'
        jmp     putchar
put_hex4_alpha:
        pop     A
        add     A, ='A'-10
        jmp     putchar

str_float:
        .byte   'f', 'l', 'o', 'a', 't', ' ', 0
str_int:
        .byte   'i', 'n', 't', ' ', 0
str_long:
        .byte   'l', 'o', 'n', 'g', ' ', 0

cases:
        .dbyte  case_add, X'0000, X'3FC0, X'0000, X'4010; 1.5 + 2.25
        .dbyte  case_add, X'0000, X'3FC0, X'0000, X'C010; 1.5 + -2.25
        .dbyte  case_add, X'0000, X'BFC0, X'0000, X'C010
        .dbyte  case_add, X'0000, X'4010, X'0000, X'BFC0
        .dbyte  case_add, X'0000, X'3FC0, X'0000, X'BFC0; equal and opposite: +0
        .dbyte  case_add, X'0000, X'0000, X'0000, X'C010
        .dbyte  case_add, X'0000, X'C010, X'0000, X'0000
        .dbyte  case_add, X'0000, X'8000, X'0000, X'8000; -0 + -0: +0
        .dbyte  case_add, X'FFFF, X'3FFF, X'0001, X'3F80; a carry out
        .dbyte  case_add, X'0000, X'3F80, X'8081, X'3B80; aligned by 8 bits
        .dbyte  case_add, X'0000, X'3F80, X'8081, X'3780; by 16
        .dbyte  case_add, X'0000, X'3F80, X'0000, X'3380; by 24: too small to count
        .dbyte  case_add, X'0000, X'3F80, X'FFFF, X'3C7F; by 7
        .dbyte  case_add, X'E6B7, X'4640, X'E979, X'42F6; 12345.678 + 123.456
        .dbyte  case_add, X'E6B7, X'4640, X'E979, X'C2F6
        .dbyte  case_add, X'0001, X'3F80, X'0000, X'BF80; all but the last bit cancel
        .dbyte  case_add, X'FFFF, X'7F7F, X'FFFF, X'7F7F; overflow
        .dbyte  case_add, X'FFFF, X'FF7F, X'0000, X'FF00
        .dbyte  case_add, X'0001, X'0080, X'0000, X'8080; underflow
        .dbyte  case_sub, X'0000, X'3FC0, X'0000, X'4010
        .dbyte  case_sub, X'0000, X'4010, X'0000, X'3FC0
        .dbyte  case_sub, X'0000, X'BFC0, X'0000, X'4010
        .dbyte  case_sub, X'0FDB, X'4049, X'F854, X'402D; pi - e
        .dbyte  case_sub, X'0000, X'3F80, X'0000, X'3400; aligned by 23
        .dbyte  case_sub, X'0000, X'3F80, X'FF00, X'3BFF
        .dbyte  case_sub, X'8000, X'3F80, X'0001, X'3F80; 7 bits cancel
        .dbyte  case_sub, X'0FDB, X'4049, X'0FDB, X'4049
        .dbyte  case_sub, X'0000, X'0000, X'0000, X'3FC0
        .dbyte  case_sub, X'FFFF, X'7F7F, X'FFFF, X'FF7F
        .dbyte  case_mul, X'0000, X'3FC0, X'0000, X'4020; 1.5 * 2.5
        .dbyte  case_mul, X'0000, X'3FC0, X'0000, X'C020
        .dbyte  case_mul, X'0000, X'BFC0, X'0000, X'C020
        .dbyte  case_mul, X'0FDB, X'4049, X'F854, X'402D
        .dbyte  case_mul, X'0FDB, X'4049, X'0FDB, X'4049; a square
        .dbyte  case_mul, X'0FDB, X'C049, X'0FDB, X'C049
        .dbyte  case_mul, X'00FF, X'3F80, X'FF01, X'3F80; the low bytes count
        .dbyte  case_mul, X'E6B7, X'4640, X'E97A, X'C2F6
        .dbyte  case_mul, X'FE00, X'3FFF, X'FE00, X'3FFF
        .dbyte  case_mul, X'0000, X'0000, X'0000, X'C020
        .dbyte  case_mul, X'0000, X'C020, X'0000, X'8000
        .dbyte  case_mul, X'0000, X'7F00, X'FFFF, X'3FFF; just in range
        .dbyte  case_mul, X'0000, X'7F00, X'0000, X'4000; overflow
        .dbyte  case_mul, X'0000, X'7F00, X'0000, X'C000
        .dbyte  case_mul, X'0000, X'0080, X'0000, X'3F80; just in range
        .dbyte  case_mul, X'0000, X'8080, X'0000, X'3F00; underflow
        .dbyte  case_div, X'0000, X'40F0, X'0000, X'4020; 7.5 / 2.5
        .dbyte  case_div, X'0000, X'3F80, X'0000, X'4040; 1 / 3
        .dbyte  case_div, X'0000, X'BF80, X'0000, X'4040
        .dbyte  case_div, X'0000, X'C040, X'0000, X'BF80
        .dbyte  case_div, X'0FDB, X'4049, X'F854, X'402D
        .dbyte  case_div, X'F854, X'402D, X'0FDB, X'4049
        .dbyte  case_div, X'E6B7, X'4640, X'E979, X'C2F6
        .dbyte  case_div, X'0FDB, X'4049, X'0FDB, X'4049
        .dbyte  case_div, X'0000, X'3F80, X'FFFF, X'3FFF
        .dbyte  case_div, X'0000, X'0000, X'0000, X'C040
        .dbyte  case_div, X'0000, X'3F80, X'0000, X'0000; by zero: the largest
        .dbyte  case_div, X'0000, X'BF80, X'0000, X'0000
        .dbyte  case_div, X'0000, X'0000, X'0000, X'0000
        .dbyte  case_div, X'0000, X'7F00, X'0000, X'3F00; overflow
        .dbyte  case_div, X'0000, X'7F00, X'0000, X'BF00
        .dbyte  case_div, X'0000, X'0080, X'0000, X'3F80; just in range
        .dbyte  case_div, X'0000, X'0080, X'0000, X'C000; underflow
        .dbyte  case_cmp, X'0000, X'3FC0, X'0000, X'4020
        .dbyte  case_cmp, X'0000, X'4020, X'0000, X'3FC0
        .dbyte  case_cmp, X'0000, X'4020, X'0000, X'4020
        .dbyte  case_cmp, X'0000, X'C020, X'0000, X'BFC0
        .dbyte  case_cmp, X'0000, X'BFC0, X'0000, X'C020
        .dbyte  case_cmp, X'0000, X'C020, X'0000, X'C020
        .dbyte  case_cmp, X'0000, X'BFC0, X'0000, X'3FC0
        .dbyte  case_cmp, X'0000, X'3FC0, X'0000, X'BFC0
        .dbyte  case_cmp, X'0000, X'0000, X'0000, X'8000; 0 = -0
        .dbyte  case_cmp, X'0000, X'0000, X'0000, X'BFC0
        .dbyte  case_cmp, X'0000, X'0000, X'0000, X'3FC0
        .dbyte  case_cmp, X'8000, X'3F80, X'7FFF, X'3F80; the low words decide
        .dbyte  case_cmp, X'8000, X'BF80, X'7FFF, X'BF80
        .dbyte  case_flti, X'0000, X'0000, 0, 0
        .dbyte  case_flti, X'0001, X'0000, 0, 0
        .dbyte  case_flti, X'FFFF, X'0000, 0, 0         ; -1
        .dbyte  case_flti, X'012C, X'0000, 0, 0         ; 300
        .dbyte  case_flti, X'7FFF, X'0000, 0, 0
        .dbyte  case_flti, X'8000, X'0000, 0, 0         ; -32768
        .dbyte  case_flti, X'3039, X'0000, 0, 0         ; 12345
        .dbyte  case_fltl, X'0000, X'0000, 0, 0
        .dbyte  case_fltl, X'0001, X'0000, 0, 0
        .dbyte  case_fltl, X'FFFF, X'FFFF, 0, 0
        .dbyte  case_fltl, X'CD15, X'075B, 0, 0         ; 123456789
        .dbyte  case_fltl, X'32EB, X'F8A4, 0, 0         ; -123456789
        .dbyte  case_fltl, X'FFFF, X'7FFF, 0, 0
        .dbyte  case_fltl, X'0000, X'8000, 0, 0
        .dbyte  case_fltl, X'2345, X'0001, 0, 0
        .dbyte  case_fltl, X'0000, X'FFFF, 0, 0
        .dbyte  case_fixi, X'0000, X'0000, 0, 0
        .dbyte  case_fixi, X'FFFF, X'3F7F, 0, 0         ; just below 1
        .dbyte  case_fixi, X'0000, X'4020, 0, 0         ; 2.5
        .dbyte  case_fixi, X'0000, X'C020, 0, 0
        .dbyte  case_fixi, X'FFFF, X'46FF, 0, 0         ; just below 32768
        .dbyte  case_fixi, X'0000, X'4700, 0, 0
        .dbyte  case_fixi, X'E6B7, X'4640, 0, 0         ; 12345.678
        .dbyte  case_fixi, X'0000, X'C700, 0, 0         ; -32768
        .dbyte  case_fixi, X'0000, X'C780, 0, 0
        .dbyte  case_fixl, X'FFFF, X'3F7F, 0, 0
        .dbyte  case_fixl, X'0000, X'4020, 0, 0
        .dbyte  case_fixl, X'0000, X'C020, 0, 0
        .dbyte  case_fixl, X'79A3, X'4CEB, 0, 0         ; 123456792
        .dbyte  case_fixl, X'79A3, X'CCEB, 0, 0
        .dbyte  case_fixl, X'00FF, X'4780, 0, 0         ; 65537.99
        .dbyte  case_fixl, X'E6B7, X'C640, 0, 0
        .dbyte  case_fixl, X'FFFF, X'4EFF, 0, 0
        .dbyte  case_fixl, X'0000, X'4F00, 0, 0         ; 2^31
        .dbyte  case_fixl, X'0000, X'CF00, 0, 0
        .dbyte  case_fixl, X'0000, X'CF80, 0, 0
        .dbyte  0
