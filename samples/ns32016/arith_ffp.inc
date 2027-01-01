;;; -*- mode: asm; mode: flyspell-prog; -*-
;;; Call every entry of our own fast floating point, ffp.asm, on the
;;; cases of ../arith/arith_ffp.py, and print the results as the hex of
;;; their bits, which must match ../arith/arith_ffp.golden.

;;; Print every case; the library keeps R6 and R7
;;; @clobber R0-R7
arith_ffp:
        movd    cases, r7
arith_ffp_loop:
        movd    0(r7), r6
        cmpqd   0, r6
        beq     arith_ffp_exit
        jsr     0(r6)
        bsr     newline
        addd    CASE_SIZE, r7
        br      arith_ffp_loop
arith_ffp_exit:
        ret     0

;;; A case, which R7 points to: its routine below, and A and B
CASE_A:         equ     4
CASE_B:         equ     8
CASE_SIZE:      equ     12

case_add:
        movb    '+', r0
        bsr     print_load
        bsr     FADD
        br      print_result
case_sub:
        movb    '-', r0
        bsr     print_load
        bsr     FSUB
        br      print_result
case_mul:
        movb    '*', r0
        bsr     print_load
        bsr     FMUL
        br      print_result
case_div:
        movb    '/', r0
        bsr     print_load
        bsr     FDIV
print_result:                   ; " = R0"
        bsr     print_equal
        br      put_hex32

case_cmp:                       ; "A rel B"
        bsr     load_ab
        bsr     FCMP
        beq     case_cmp_eq
        bgt     case_cmp_gt
        movb    '<', r0
        br      print_expr
case_cmp_gt:
        movb    '>', r0
        br      print_expr
case_cmp_eq:
        movb    '=', r0

;;; Print "A op B"
;;; @param R0 op
;;; @clobber R0-R2
print_expr:
        movd    r0, tos
        movd    CASE_A(r7), r1
        bsr     put_hex32
        bsr     putspace
        movd    tos, r0
        bsr     putchar
        bsr     putspace
        movd    CASE_B(r7), r1
        br      put_hex32

case_flti:                      ; "float word = result"
        movd    str_float, r1
        bsr     puts
        movd    CASE_A(r7), r1
        bsr     put_hex16
        bsr     load_ab
        bsr     FLTI
        br      print_result
case_fltl:                      ; "float long = result"
        movd    str_float, r1
        bsr     print_str_a
        bsr     FLTL
        br      print_result
case_fixi:                      ; "int A = word"
        movd    str_int, r1
        bsr     print_str_a
        bsr     FIXI
        bsr     print_equal
        br      put_hex16
case_fixl:                      ; "long A = long"
        movd    str_long, r1
        bsr     print_str_a
        bsr     FIXL
        br      print_result

;;; Print "A op B", and load the operands
;;; @param R0 op
;;; @return R0 A
;;; @return R1 B
;;; @clobber R2
print_load:
        bsr     print_expr
;;; Load the operands
;;; @return R0 A
;;; @return R1 B
load_ab:
        movd    CASE_A(r7), r0
        movd    CASE_B(r7), r1
        ret     0

;;; Print a string and A, and load the operands
;;; @param R1 string
;;; @return R0 A
;;; @return R1 B
;;; @clobber R2
print_str_a:
        bsr     puts
        movd    CASE_A(r7), r1
        bsr     put_hex32
        br      load_ab

;;; Print " = "
;;; @param R0 result
;;; @return R1 result
;;; @clobber R0
print_equal:
        movd    r0, r1
        bsr     putspace
        movb    '=', r0
        bsr     putchar
        br      putspace

;;; Print a NUL-terminated string
;;; @param R1 string
;;; @clobber R0 R1
puts:
        movb    0(r1), r0
        cmpqb   0, r0
        beq     puts_end
        bsr     putchar
        addqd   1, r1
        br      puts
puts_end:
        ret     0

;;; Print R1 in hex
;;; @clobber R0-R2
put_hex32:
        movb    8, r2           ; digits
        br      put_hex_loop
;;; Print R1's low word in hex
;;; @clobber R0-R2
put_hex16:
        rotd    16, r1
        movb    4, r2
put_hex_loop:
        rotd    4, r1           ; the top digit to bits 0-3
        movd    r1, r0
        andd    0x0F, r0
        cmpb    r0, 10
        blo     put_hex_dec
        addb    'A'-'0'-10, r0
put_hex_dec:
        addb    '0', r0
        bsr     putchar
        addqb   -1, r2
        cmpqb   0, r2
        bne     put_hex_loop
        ret     0

str_float:      .byte   "float ", 0
str_int:        .byte   "int ", 0
str_long:       .byte   "long ", 0

        .align  4
cases:
        .double case_add, 0x3FC00000, 0x40100000  ; 1.5 + 2.25
        .double case_add, 0x3FC00000, 0xC0100000  ; 1.5 + -2.25
        .double case_add, 0xBFC00000, 0xC0100000
        .double case_add, 0x40100000, 0xBFC00000
        .double case_add, 0x3FC00000, 0xBFC00000  ; equal and opposite: +0
        .double case_add, 0x00000000, 0xC0100000
        .double case_add, 0xC0100000, 0x00000000
        .double case_add, 0x80000000, 0x80000000  ; -0 + -0: +0
        .double case_add, 0x3FFFFFFF, 0x3F800001  ; a carry out
        .double case_add, 0x3F800000, 0x3B808081  ; aligned by 8 bits
        .double case_add, 0x3F800000, 0x37808081  ; by 16
        .double case_add, 0x3F800000, 0x33800000  ; by 24: too small to count
        .double case_add, 0x3F800000, 0x3C7FFFFF  ; by 7
        .double case_add, 0x4640E6B7, 0x42F6E979  ; 12345.678 + 123.456
        .double case_add, 0x4640E6B7, 0xC2F6E979
        .double case_add, 0x3F800001, 0xBF800000  ; all but the last bit cancel
        .double case_add, 0x7F7FFFFF, 0x7F7FFFFF  ; overflow
        .double case_add, 0xFF7FFFFF, 0xFF000000
        .double case_add, 0x00800001, 0x80800000  ; underflow
        .double case_sub, 0x3FC00000, 0x40100000
        .double case_sub, 0x40100000, 0x3FC00000
        .double case_sub, 0xBFC00000, 0x40100000
        .double case_sub, 0x40490FDB, 0x402DF854  ; pi - e
        .double case_sub, 0x3F800000, 0x34000000  ; aligned by 23
        .double case_sub, 0x3F800000, 0x3BFFFF00
        .double case_sub, 0x3F808000, 0x3F800001  ; 7 bits cancel
        .double case_sub, 0x40490FDB, 0x40490FDB
        .double case_sub, 0x00000000, 0x3FC00000
        .double case_sub, 0x7F7FFFFF, 0xFF7FFFFF
        .double case_mul, 0x3FC00000, 0x40200000  ; 1.5 * 2.5
        .double case_mul, 0x3FC00000, 0xC0200000
        .double case_mul, 0xBFC00000, 0xC0200000
        .double case_mul, 0x40490FDB, 0x402DF854
        .double case_mul, 0x40490FDB, 0x40490FDB  ; a square
        .double case_mul, 0xC0490FDB, 0xC0490FDB
        .double case_mul, 0x3F8000FF, 0x3F80FF01  ; the low bytes count
        .double case_mul, 0x4640E6B7, 0xC2F6E97A
        .double case_mul, 0x3FFFFE00, 0x3FFFFE00
        .double case_mul, 0x00000000, 0xC0200000
        .double case_mul, 0xC0200000, 0x80000000
        .double case_mul, 0x7F000000, 0x3FFFFFFF  ; just in range
        .double case_mul, 0x7F000000, 0x40000000  ; overflow
        .double case_mul, 0x7F000000, 0xC0000000
        .double case_mul, 0x00800000, 0x3F800000  ; just in range
        .double case_mul, 0x80800000, 0x3F000000  ; underflow
        .double case_div, 0x40F00000, 0x40200000  ; 7.5 / 2.5
        .double case_div, 0x3F800000, 0x40400000  ; 1 / 3
        .double case_div, 0xBF800000, 0x40400000
        .double case_div, 0xC0400000, 0xBF800000
        .double case_div, 0x40490FDB, 0x402DF854
        .double case_div, 0x402DF854, 0x40490FDB
        .double case_div, 0x4640E6B7, 0xC2F6E979
        .double case_div, 0x40490FDB, 0x40490FDB
        .double case_div, 0x3F800000, 0x3FFFFFFF
        .double case_div, 0x00000000, 0xC0400000
        .double case_div, 0x3F800000, 0x00000000  ; by zero: the largest
        .double case_div, 0xBF800000, 0x00000000
        .double case_div, 0x00000000, 0x00000000
        .double case_div, 0x7F000000, 0x3F000000  ; overflow
        .double case_div, 0x7F000000, 0xBF000000
        .double case_div, 0x00800000, 0x3F800000  ; just in range
        .double case_div, 0x00800000, 0xC0000000  ; underflow
        .double case_cmp, 0x3FC00000, 0x40200000
        .double case_cmp, 0x40200000, 0x3FC00000
        .double case_cmp, 0x40200000, 0x40200000
        .double case_cmp, 0xC0200000, 0xBFC00000
        .double case_cmp, 0xBFC00000, 0xC0200000
        .double case_cmp, 0xC0200000, 0xC0200000
        .double case_cmp, 0xBFC00000, 0x3FC00000
        .double case_cmp, 0x3FC00000, 0xBFC00000
        .double case_cmp, 0x00000000, 0x80000000  ; 0 = -0
        .double case_cmp, 0x00000000, 0xBFC00000
        .double case_cmp, 0x00000000, 0x3FC00000
        .double case_cmp, 0x3F808000, 0x3F807FFF  ; the low words decide
        .double case_cmp, 0xBF808000, 0xBF807FFF
        .double case_flti, 0x00000000, 0
        .double case_flti, 0x00000001, 0
        .double case_flti, 0x0000FFFF, 0        ; -1
        .double case_flti, 0x0000012C, 0        ; 300
        .double case_flti, 0x00007FFF, 0
        .double case_flti, 0x00008000, 0        ; -32768
        .double case_flti, 0x00003039, 0        ; 12345
        .double case_fltl, 0x00000000, 0
        .double case_fltl, 0x00000001, 0
        .double case_fltl, 0xFFFFFFFF, 0
        .double case_fltl, 0x075BCD15, 0        ; 123456789
        .double case_fltl, 0xF8A432EB, 0        ; -123456789
        .double case_fltl, 0x7FFFFFFF, 0
        .double case_fltl, 0x80000000, 0
        .double case_fltl, 0x00012345, 0
        .double case_fltl, 0xFFFF0000, 0
        .double case_fixi, 0x00000000, 0
        .double case_fixi, 0x3F7FFFFF, 0        ; just below 1
        .double case_fixi, 0x40200000, 0        ; 2.5
        .double case_fixi, 0xC0200000, 0
        .double case_fixi, 0x46FFFFFF, 0        ; just below 32768
        .double case_fixi, 0x47000000, 0
        .double case_fixi, 0x4640E6B7, 0        ; 12345.678
        .double case_fixi, 0xC7000000, 0        ; -32768
        .double case_fixi, 0xC7800000, 0
        .double case_fixl, 0x3F7FFFFF, 0
        .double case_fixl, 0x40200000, 0
        .double case_fixl, 0xC0200000, 0
        .double case_fixl, 0x4CEB79A3, 0        ; 123456792
        .double case_fixl, 0xCCEB79A3, 0
        .double case_fixl, 0x478000FF, 0        ; 65537.99
        .double case_fixl, 0xC640E6B7, 0
        .double case_fixl, 0x4EFFFFFF, 0
        .double case_fixl, 0x4F000000, 0        ; 2^31
        .double case_fixl, 0xCF000000, 0
        .double case_fixl, 0xCF800000, 0
        .double 0
