;;; -*- mode: asm; mode: flyspell-prog; -*-
;;; Call every entry of our own fast floating point, ffp.asm, on the
;;; cases of ../arith/arith_ffp.py, and print the results as the hex of
;;; their bits, which must match ../arith/arith_ffp.golden.

;;; Print every case; the library keeps R8 and R9
;;; @clobber R0-R9
arith_ffp:
        ld      r8, #cases
arith_ffp_loop:
        ld      r9, @r8
        test    r9
        ret     z
        call    @r9
        call    newline
        inc     r8, #CASE_SIZE
        jr      arith_ffp_loop

;;; A case, which R8 points to: its routine below, and A and B
CASE_A:         equ     2
CASE_B:         equ     6
CASE_SIZE:      equ     10

case_add:
        ldb     rl0, #'+'
        call    print_load
        call    FADD
        jr      print_result
case_sub:
        ldb     rl0, #'-'
        call    print_load
        call    FSUB
        jr      print_result
case_mul:
        ldb     rl0, #'*'
        call    print_load
        call    FMUL
        jr      print_result
case_div:
        ldb     rl0, #'/'
        call    print_load
        call    FDIV
print_result:                   ; " = RR0"
        call    print_equal
        ldl     rr2, rr0
        jp      put_hex32

case_cmp:                       ; "A rel B"
        call    load_ab
        call    FCMP
        jr      eq, case_cmp_eq
        jr      gt, case_cmp_gt
        ldb     rl0, #'<'
        jr      print_expr
case_cmp_gt:
        ldb     rl0, #'>'
        jr      print_expr
case_cmp_eq:
        ldb     rl0, #'='

;;; Print "A op B"
;;; @param RL0 op
;;; @clobber R0-R4
print_expr:
        push    @sp, r0
        ldl     rr2, r8(#CASE_A)
        call    put_hex32
        call    putspace
        pop     r0, @sp
        call    putchar
        call    putspace
        ldl     rr2, r8(#CASE_B)
        jp      put_hex32

case_flti:                      ; "float word = result"
        ld      r2, #str_float
        call    puts
        call    load_ab
        call    put_hex16
        call    load_ab
        call    FLTI
        jr      print_result
case_fltl:                      ; "float long = result"
        ld      r2, #str_float
        call    print_str_a
        call    FLTL
        jr      print_result
case_fixi:                      ; "int A = word"
        ld      r2, #str_int
        call    print_str_a
        call    FIXI
        call    print_equal
        jr      put_hex16
case_fixl:                      ; "long A = long"
        ld      r2, #str_long
        call    print_str_a
        call    FIXL
        jr      print_result

;;; Print a string and A, and load the operands
;;; @param R2 string
;;; @return RR0 A
;;; @return RR2 B
;;; @clobber R4
print_str_a:
        call    puts
        ldl     rr2, r8(#CASE_A)
        call    put_hex32
        jr      load_ab

;;; Print "A op B", and load the operands
;;; @param RL0 op
;;; @return RR0 A
;;; @return RR2 B
;;; @clobber R4
print_load:
        call    print_expr
;;; Load the operands
;;; @return RR0 A
;;; @return RR2 B
load_ab:
        ldl     rr0, r8(#CASE_A)
        ldl     rr2, r8(#CASE_B)
        ret

;;; Print " = "
print_equal:
        push    @sp, r0
        call    putspace
        ldb     rl0, #'='
        call    putchar
        call    putspace
        pop     r0, @sp
        ret

;;; Print a NUL-terminated string
;;; @param R2 string
;;; @clobber R0 R2
puts:
        ldb     rl0, @r2
        testb   rl0
        ret     z
        call    putchar
        inc     r2, #1
        jr      puts

;;; Print uint32_t in hex
;;; @param RR2 value
;;; @clobber R0 R1 R4
put_hex32:
        ld      r1, r2
        call    put_hex16
        ld      r1, r3
;;; Print uint16_t in hex
;;; @param R1 value
;;; @clobber R0 R4
put_hex16:
        ld      r4, #4          ; digits
put_hex_loop:
        rl      r1, #2
        rl      r1, #2          ; the top digit to bits 0-3
        ldb     rl0, rl1
        andb    rl0, #0FH
        addb    rl0, #'0'
        cpb     rl0, #'9'
        jr      ule, put_hex_out
        addb    rl0, #'A'-'9'-1
put_hex_out:
        call    putchar
        dec     r4, #1
        jr      nz, put_hex_loop
        ret

str_float:      byte    'float ', 0
str_int:        byte    'int ', 0
str_long:       byte    'long ', 0

        align   2
cases:
        word    case_add, 3FC0H, 0000H, 4010H, 0000H            ; 1.5 + 2.25
        word    case_add, 3FC0H, 0000H, 0C010H, 0000H           ; 1.5 + -2.25
        word    case_add, 0BFC0H, 0000H, 0C010H, 0000H
        word    case_add, 4010H, 0000H, 0BFC0H, 0000H
        word    case_add, 3FC0H, 0000H, 0BFC0H, 0000H           ; equal and opposite: +0
        word    case_add, 0000H, 0000H, 0C010H, 0000H
        word    case_add, 0C010H, 0000H, 0000H, 0000H
        word    case_add, 8000H, 0000H, 8000H, 0000H            ; -0 + -0: +0
        word    case_add, 3FFFH, 0FFFFH, 3F80H, 0001H           ; a carry out
        word    case_add, 3F80H, 0000H, 3B80H, 8081H            ; aligned by 8 bits
        word    case_add, 3F80H, 0000H, 3780H, 8081H            ; by 16
        word    case_add, 3F80H, 0000H, 3380H, 0000H            ; by 24: too small to count
        word    case_add, 3F80H, 0000H, 3C7FH, 0FFFFH           ; by 7
        word    case_add, 4640H, 0E6B7H, 42F6H, 0E979H          ; 12345.678 + 123.456
        word    case_add, 4640H, 0E6B7H, 0C2F6H, 0E979H
        word    case_add, 3F80H, 0001H, 0BF80H, 0000H           ; all but the last bit cancel
        word    case_add, 7F7FH, 0FFFFH, 7F7FH, 0FFFFH          ; overflow
        word    case_add, 0FF7FH, 0FFFFH, 0FF00H, 0000H
        word    case_add, 0080H, 0001H, 8080H, 0000H            ; underflow
        word    case_sub, 3FC0H, 0000H, 4010H, 0000H
        word    case_sub, 4010H, 0000H, 3FC0H, 0000H
        word    case_sub, 0BFC0H, 0000H, 4010H, 0000H
        word    case_sub, 4049H, 0FDBH, 402DH, 0F854H           ; pi - e
        word    case_sub, 3F80H, 0000H, 3400H, 0000H            ; aligned by 23
        word    case_sub, 3F80H, 0000H, 3BFFH, 0FF00H
        word    case_sub, 3F80H, 8000H, 3F80H, 0001H            ; 7 bits cancel
        word    case_sub, 4049H, 0FDBH, 4049H, 0FDBH
        word    case_sub, 0000H, 0000H, 3FC0H, 0000H
        word    case_sub, 7F7FH, 0FFFFH, 0FF7FH, 0FFFFH
        word    case_mul, 3FC0H, 0000H, 4020H, 0000H            ; 1.5 * 2.5
        word    case_mul, 3FC0H, 0000H, 0C020H, 0000H
        word    case_mul, 0BFC0H, 0000H, 0C020H, 0000H
        word    case_mul, 4049H, 0FDBH, 402DH, 0F854H
        word    case_mul, 4049H, 0FDBH, 4049H, 0FDBH            ; a square
        word    case_mul, 0C049H, 0FDBH, 0C049H, 0FDBH
        word    case_mul, 3F80H, 00FFH, 3F80H, 0FF01H           ; the low bytes count
        word    case_mul, 4640H, 0E6B7H, 0C2F6H, 0E97AH
        word    case_mul, 3FFFH, 0FE00H, 3FFFH, 0FE00H
        word    case_mul, 0000H, 0000H, 0C020H, 0000H
        word    case_mul, 0C020H, 0000H, 8000H, 0000H
        word    case_mul, 7F00H, 0000H, 3FFFH, 0FFFFH           ; just in range
        word    case_mul, 7F00H, 0000H, 4000H, 0000H            ; overflow
        word    case_mul, 7F00H, 0000H, 0C000H, 0000H
        word    case_mul, 0080H, 0000H, 3F80H, 0000H            ; just in range
        word    case_mul, 8080H, 0000H, 3F00H, 0000H            ; underflow
        word    case_div, 40F0H, 0000H, 4020H, 0000H            ; 7.5 / 2.5
        word    case_div, 3F80H, 0000H, 4040H, 0000H            ; 1 / 3
        word    case_div, 0BF80H, 0000H, 4040H, 0000H
        word    case_div, 0C040H, 0000H, 0BF80H, 0000H
        word    case_div, 4049H, 0FDBH, 402DH, 0F854H
        word    case_div, 402DH, 0F854H, 4049H, 0FDBH
        word    case_div, 4640H, 0E6B7H, 0C2F6H, 0E979H
        word    case_div, 4049H, 0FDBH, 4049H, 0FDBH
        word    case_div, 3F80H, 0000H, 3FFFH, 0FFFFH
        word    case_div, 0000H, 0000H, 0C040H, 0000H
        word    case_div, 3F80H, 0000H, 0000H, 0000H            ; by zero: the largest
        word    case_div, 0BF80H, 0000H, 0000H, 0000H
        word    case_div, 0000H, 0000H, 0000H, 0000H
        word    case_div, 7F00H, 0000H, 3F00H, 0000H            ; overflow
        word    case_div, 7F00H, 0000H, 0BF00H, 0000H
        word    case_div, 0080H, 0000H, 3F80H, 0000H            ; just in range
        word    case_div, 0080H, 0000H, 0C000H, 0000H           ; underflow
        word    case_cmp, 3FC0H, 0000H, 4020H, 0000H
        word    case_cmp, 4020H, 0000H, 3FC0H, 0000H
        word    case_cmp, 4020H, 0000H, 4020H, 0000H
        word    case_cmp, 0C020H, 0000H, 0BFC0H, 0000H
        word    case_cmp, 0BFC0H, 0000H, 0C020H, 0000H
        word    case_cmp, 0C020H, 0000H, 0C020H, 0000H
        word    case_cmp, 0BFC0H, 0000H, 3FC0H, 0000H
        word    case_cmp, 3FC0H, 0000H, 0BFC0H, 0000H
        word    case_cmp, 0000H, 0000H, 8000H, 0000H            ; 0 = -0
        word    case_cmp, 0000H, 0000H, 0BFC0H, 0000H
        word    case_cmp, 0000H, 0000H, 3FC0H, 0000H
        word    case_cmp, 3F80H, 8000H, 3F80H, 7FFFH            ; the low words decide
        word    case_cmp, 0BF80H, 8000H, 0BF80H, 7FFFH
        word    case_flti, 0000H, 0000H, 0, 0
        word    case_flti, 0000H, 0001H, 0, 0
        word    case_flti, 0000H, 0FFFFH, 0, 0                  ; -1
        word    case_flti, 0000H, 012CH, 0, 0                   ; 300
        word    case_flti, 0000H, 7FFFH, 0, 0
        word    case_flti, 0000H, 8000H, 0, 0                   ; -32768
        word    case_flti, 0000H, 3039H, 0, 0                   ; 12345
        word    case_fltl, 0000H, 0000H, 0, 0
        word    case_fltl, 0000H, 0001H, 0, 0
        word    case_fltl, 0FFFFH, 0FFFFH, 0, 0
        word    case_fltl, 075BH, 0CD15H, 0, 0                  ; 123456789
        word    case_fltl, 0F8A4H, 32EBH, 0, 0                  ; -123456789
        word    case_fltl, 7FFFH, 0FFFFH, 0, 0
        word    case_fltl, 8000H, 0000H, 0, 0
        word    case_fltl, 0001H, 2345H, 0, 0
        word    case_fltl, 0FFFFH, 0000H, 0, 0
        word    case_fixi, 0000H, 0000H, 0, 0
        word    case_fixi, 3F7FH, 0FFFFH, 0, 0                  ; just below 1
        word    case_fixi, 4020H, 0000H, 0, 0                   ; 2.5
        word    case_fixi, 0C020H, 0000H, 0, 0
        word    case_fixi, 46FFH, 0FFFFH, 0, 0                  ; just below 32768
        word    case_fixi, 4700H, 0000H, 0, 0
        word    case_fixi, 4640H, 0E6B7H, 0, 0                  ; 12345.678
        word    case_fixi, 0C700H, 0000H, 0, 0                  ; -32768
        word    case_fixi, 0C780H, 0000H, 0, 0
        word    case_fixl, 3F7FH, 0FFFFH, 0, 0
        word    case_fixl, 4020H, 0000H, 0, 0
        word    case_fixl, 0C020H, 0000H, 0, 0
        word    case_fixl, 4CEBH, 79A3H, 0, 0                   ; 123456792
        word    case_fixl, 0CCEBH, 79A3H, 0, 0
        word    case_fixl, 4780H, 00FFH, 0, 0                   ; 65537.99
        word    case_fixl, 0C640H, 0E6B7H, 0, 0
        word    case_fixl, 4EFFH, 0FFFFH, 0, 0
        word    case_fixl, 4F00H, 0000H, 0, 0                   ; 2^31
        word    case_fixl, 0CF00H, 0000H, 0, 0
        word    case_fixl, 0CF80H, 0000H, 0, 0
        word    0
