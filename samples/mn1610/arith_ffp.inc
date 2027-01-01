*** -*- mode: asm; mode: flyspell-prog; -*-
*** Call every entry of our own fast floating point, ffp.asm, on the
*** cases of ../arith/arith_ffp.py, and print the results as the hex of
*** their bits, which must match ../arith/arith_ffp.golden.

*** Print every case
*** @clobber R0 R1 R2 X0 X1
arith_ffp:
        l       X1, I_cases
arith_ffp_loop:
        st      X1, vCase
        l       R0, 0(X1)
        or      R0, R0, nz      skip if not the end
        ret
        st      R0, vProc
        bal     (vProc)
        bal     (I_newline)
        l       X1, vCase
        ai      X1, CASE_SIZE
        b       arith_ffp_loop

*** A case, which vCase points to: its routine below, and A and B, the
*** high word first
CASE_A: equ     1
CASE_B: equ     3
CASE_SIZE:      equ     5

case_add:
        mvi     R0, '+'
        bal     (I_print_load)
        bal     (ffpAdd)
        b       print_result
case_sub:
        mvi     R0, '-'
        bal     (I_print_load)
        bal     (ffpSub)
        b       print_result
case_mul:
        mvi     R0, '*'
        bal     (I_print_load)
        bal     (ffpMul)
        b       print_result
case_div:
        mvi     R0, '/'
        bal     (I_print_load)
        bal     (ffpDiv)
*** Print " = R0:R1"
print_result:
        st      R0, vRh
        st      R1, vRl
        bal     (I_print_equal)
        l       R0, vRh
        bal     (I_put_hex16)
        l       R0, vRl
        b       (I_put_hex16)

*** "A rel B"
case_cmp:
        bal     (I_load_ab)
        bal     (ffpCmp)
        mvi     R0, '='
        or      R2, R2, nz      skip if A!=B
        b       print_expr
        mvi     R0, '>'
        tbit    R2, 0, z        skip if A>B
        mvi     R0, '<'

*** Print "A op B"
*** @param R0 op
*** @clobber R0 R1 X1
print_expr:
        st      R0, vOp
        bal     (I_print_a)
        bal     (I_putspace)
        l       R0, vOp
        bal     (I_putchar)
        bal     (I_putspace)
        l       X1, vCase
        l       R0, CASE_B(X1)
        bal     (I_put_hex16)
        l       X1, vCase
        l       R0, CASE_B+1(X1)
        b       (I_put_hex16)

*** "float word = result"
case_flti:
        l       X0, I_str_float
        bal     (I_puts)
        l       X1, vCase
        l       R0, CASE_A+1(X1)
        bal     (I_put_hex16)
        l       X1, vCase
        l       R0, CASE_A+1(X1)
        bal     (ffpFlti)
        b       (I_print_result)
*** "float long = result"
case_fltl:
        l       X0, I_str_float
        bal     (I_puts)
        bal     (I_print_a)
        bal     (I_load_ab)
        bal     (ffpFltl)
        b       (I_print_result)
*** "int A = word"
case_fixi:
        l       X0, I_str_int
        bal     (I_puts)
        bal     (I_print_a)
        bal     (I_load_ab)
        bal     (ffpFixi)
        st      R0, vRh
        bal     (I_print_equal)
        l       R0, vRh
        b       (I_put_hex16)
*** "long A = long"
case_fixl:
        l       X0, I_str_long
        bal     (I_puts)
        bal     (I_print_a)
        bal     (I_load_ab)
        bal     (ffpFixl)
        b       (I_print_result)

*** Print "A op B", and load the operands
*** @param R0 op
*** @return R0:R1 A
*** @return X1 the address of B
print_load:
        bal     print_expr
*** Load the operands
*** @return R0:R1 A
*** @return X1 the address of B
load_ab:
        l       X1, vCase
        l       R0, CASE_A(X1)
        l       R1, CASE_A+1(X1)
        ai      X1, CASE_B
        ret

*** Print " = "
*** @clobber R0
print_equal:
        bal     (I_putspace)
        mvi     R0, '='
        bal     (I_putchar)
        b       (I_putspace)

*** Print a string, a character a word, which 0 ends
*** @param X0 string
*** @clobber R0 X0
puts:
        l       R0, 0(X0)
        or      R0, R0, nz      skip if not the end
        ret
        bswp    R0, R0          the character is the high byte
        bal     (I_putchar)
        ai      X0, 1
        b       puts

*** Print A in hex
*** @clobber R0 R1 X1
print_a:
        l       X1, vCase
        l       R0, CASE_A(X1)
        bal     put_hex16
        l       X1, vCase
        l       R0, CASE_A+1(X1)
*** Print uint16_t in hex
*** @param R0 value
*** @clobber R0 R1 X1
put_hex16:
        push    R0
        bswp    R0, R0
        bal     put_hex8
        pop     R0
put_hex8:
        push    R0
        sr      R0, re
        sr      R0, re
        sr      R0, re
        sr      R0, re
        bal     put_hex4
        pop     R0
put_hex4:
        l       R1, k000F
        and     R0, R1
        l       X1, I_hex_digits
        a       X1, R0
        l       R0, 0(X1)
        bswp    R0, R0          the character is the high byte
        b       (I_putchar)
hex_digits:
        dc      '0', '1', '2', '3', '4', '5', '6', '7'
        dc      '8', '9', 'A', 'B', 'C', 'D', 'E', 'F'

str_float:
        dc      'f', 'l', 'o', 'a', 't', ' ', 0
str_int:
        dc      'i', 'n', 't', ' ', 0
str_long:
        dc      'l', 'o', 'n', 'g', ' ', 0

cases:
        dc      case_add, X'3FC0', X'0000', X'4010', X'0000'   1.5 + 2.25
        dc      case_add, X'3FC0', X'0000', X'C010', X'0000'   1.5 + -2.25
        dc      case_add, X'BFC0', X'0000', X'C010', X'0000'
        dc      case_add, X'4010', X'0000', X'BFC0', X'0000'
        dc      case_add, X'3FC0', X'0000', X'BFC0', X'0000'   equal and opposite: +0
        dc      case_add, X'0000', X'0000', X'C010', X'0000'
        dc      case_add, X'C010', X'0000', X'0000', X'0000'
        dc      case_add, X'8000', X'0000', X'8000', X'0000'   A=B=-0: +0
        dc      case_add, X'3FFF', X'FFFF', X'3F80', X'0001'   a carry out
        dc      case_add, X'3F80', X'0000', X'3B80', X'8081'   aligned by 8 bits
        dc      case_add, X'3F80', X'0000', X'3780', X'8081'   by 16
        dc      case_add, X'3F80', X'0000', X'3380', X'0000'   by 24: too small to count
        dc      case_add, X'3F80', X'0000', X'3C7F', X'FFFF'   by 7
        dc      case_add, X'4640', X'E6B7', X'42F6', X'E979'   12345.678 + 123.456
        dc      case_add, X'4640', X'E6B7', X'C2F6', X'E979'
        dc      case_add, X'3F80', X'0001', X'BF80', X'0000'   all but the last bit cancel
        dc      case_add, X'7F7F', X'FFFF', X'7F7F', X'FFFF'   overflow
        dc      case_add, X'FF7F', X'FFFF', X'FF00', X'0000'
        dc      case_add, X'0080', X'0001', X'8080', X'0000'   underflow
        dc      case_sub, X'3FC0', X'0000', X'4010', X'0000'
        dc      case_sub, X'4010', X'0000', X'3FC0', X'0000'
        dc      case_sub, X'BFC0', X'0000', X'4010', X'0000'
        dc      case_sub, X'4049', X'0FDB', X'402D', X'F854'   pi - e
        dc      case_sub, X'3F80', X'0000', X'3400', X'0000'   aligned by 23
        dc      case_sub, X'3F80', X'0000', X'3BFF', X'FF00'
        dc      case_sub, X'3F80', X'8000', X'3F80', X'0001'   7 bits cancel
        dc      case_sub, X'4049', X'0FDB', X'4049', X'0FDB'
        dc      case_sub, X'0000', X'0000', X'3FC0', X'0000'
        dc      case_sub, X'7F7F', X'FFFF', X'FF7F', X'FFFF'
        dc      case_mul, X'3FC0', X'0000', X'4020', X'0000'   1.5 * 2.5
        dc      case_mul, X'3FC0', X'0000', X'C020', X'0000'
        dc      case_mul, X'BFC0', X'0000', X'C020', X'0000'
        dc      case_mul, X'4049', X'0FDB', X'402D', X'F854'
        dc      case_mul, X'4049', X'0FDB', X'4049', X'0FDB'   a square
        dc      case_mul, X'C049', X'0FDB', X'C049', X'0FDB'
        dc      case_mul, X'3F80', X'00FF', X'3F80', X'FF01'   the low bytes count
        dc      case_mul, X'4640', X'E6B7', X'C2F6', X'E97A'
        dc      case_mul, X'3FFF', X'FE00', X'3FFF', X'FE00'
        dc      case_mul, X'0000', X'0000', X'C020', X'0000'
        dc      case_mul, X'C020', X'0000', X'8000', X'0000'
        dc      case_mul, X'7F00', X'0000', X'3FFF', X'FFFF'   just in range
        dc      case_mul, X'7F00', X'0000', X'4000', X'0000'   overflow
        dc      case_mul, X'7F00', X'0000', X'C000', X'0000'
        dc      case_mul, X'0080', X'0000', X'3F80', X'0000'   just in range
        dc      case_mul, X'8080', X'0000', X'3F00', X'0000'   underflow
        dc      case_div, X'40F0', X'0000', X'4020', X'0000'   7.5 / 2.5
        dc      case_div, X'3F80', X'0000', X'4040', X'0000'   1 / 3
        dc      case_div, X'BF80', X'0000', X'4040', X'0000'
        dc      case_div, X'C040', X'0000', X'BF80', X'0000'
        dc      case_div, X'4049', X'0FDB', X'402D', X'F854'
        dc      case_div, X'402D', X'F854', X'4049', X'0FDB'
        dc      case_div, X'4640', X'E6B7', X'C2F6', X'E979'
        dc      case_div, X'4049', X'0FDB', X'4049', X'0FDB'
        dc      case_div, X'3F80', X'0000', X'3FFF', X'FFFF'
        dc      case_div, X'0000', X'0000', X'C040', X'0000'
        dc      case_div, X'3F80', X'0000', X'0000', X'0000'   by zero: the largest
        dc      case_div, X'BF80', X'0000', X'0000', X'0000'
        dc      case_div, X'0000', X'0000', X'0000', X'0000'
        dc      case_div, X'7F00', X'0000', X'3F00', X'0000'   overflow
        dc      case_div, X'7F00', X'0000', X'BF00', X'0000'
        dc      case_div, X'0080', X'0000', X'3F80', X'0000'   just in range
        dc      case_div, X'0080', X'0000', X'C000', X'0000'   underflow
        dc      case_cmp, X'3FC0', X'0000', X'4020', X'0000'
        dc      case_cmp, X'4020', X'0000', X'3FC0', X'0000'
        dc      case_cmp, X'4020', X'0000', X'4020', X'0000'
        dc      case_cmp, X'C020', X'0000', X'BFC0', X'0000'
        dc      case_cmp, X'BFC0', X'0000', X'C020', X'0000'
        dc      case_cmp, X'C020', X'0000', X'C020', X'0000'
        dc      case_cmp, X'BFC0', X'0000', X'3FC0', X'0000'
        dc      case_cmp, X'3FC0', X'0000', X'BFC0', X'0000'
        dc      case_cmp, X'0000', X'0000', X'8000', X'0000'   0 = -0
        dc      case_cmp, X'0000', X'0000', X'BFC0', X'0000'
        dc      case_cmp, X'0000', X'0000', X'3FC0', X'0000'
        dc      case_cmp, X'3F80', X'8000', X'3F80', X'7FFF'   the low words decide
        dc      case_cmp, X'BF80', X'8000', X'BF80', X'7FFF'
        dc      case_flti, X'0000', X'0000', 0, 0
        dc      case_flti, X'0000', X'0001', 0, 0
        dc      case_flti, X'0000', X'FFFF', 0, 0              A=-1
        dc      case_flti, X'0000', X'012C', 0, 0              300
        dc      case_flti, X'0000', X'7FFF', 0, 0
        dc      case_flti, X'0000', X'8000', 0, 0              A=-32768
        dc      case_flti, X'0000', X'3039', 0, 0              12345
        dc      case_fltl, X'0000', X'0000', 0, 0
        dc      case_fltl, X'0000', X'0001', 0, 0
        dc      case_fltl, X'FFFF', X'FFFF', 0, 0
        dc      case_fltl, X'075B', X'CD15', 0, 0              123456789
        dc      case_fltl, X'F8A4', X'32EB', 0, 0              A=-123456789
        dc      case_fltl, X'7FFF', X'FFFF', 0, 0
        dc      case_fltl, X'8000', X'0000', 0, 0
        dc      case_fltl, X'0001', X'2345', 0, 0
        dc      case_fltl, X'FFFF', X'0000', 0, 0
        dc      case_fixi, X'0000', X'0000', 0, 0
        dc      case_fixi, X'3F7F', X'FFFF', 0, 0              just below 1
        dc      case_fixi, X'4020', X'0000', 0, 0              2.5
        dc      case_fixi, X'C020', X'0000', 0, 0
        dc      case_fixi, X'46FF', X'FFFF', 0, 0              just below 32768
        dc      case_fixi, X'4700', X'0000', 0, 0
        dc      case_fixi, X'4640', X'E6B7', 0, 0              12345.678
        dc      case_fixi, X'C700', X'0000', 0, 0              A=-32768
        dc      case_fixi, X'C780', X'0000', 0, 0
        dc      case_fixl, X'3F7F', X'FFFF', 0, 0
        dc      case_fixl, X'4020', X'0000', 0, 0
        dc      case_fixl, X'C020', X'0000', 0, 0
        dc      case_fixl, X'4CEB', X'79A3', 0, 0              123456792
        dc      case_fixl, X'CCEB', X'79A3', 0, 0
        dc      case_fixl, X'4780', X'00FF', 0, 0              65537.99
        dc      case_fixl, X'C640', X'E6B7', 0, 0
        dc      case_fixl, X'4EFF', X'FFFF', 0, 0
        dc      case_fixl, X'4F00', X'0000', 0, 0              2^31
        dc      case_fixl, X'CF00', X'0000', 0, 0
        dc      case_fixl, X'CF80', X'0000', 0, 0
        dc      0
