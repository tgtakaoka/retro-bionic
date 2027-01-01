*** -*- mode: asm; mode: flyspell-prog; -*-
*** Call every entry of our own fast floating point, ffp.asm, on the
*** cases of ../arith/arith_ffp.py, and print the results as the hex of
*** their bits, which must match ../arith/arith_ffp.golden.
*** In TMS9900 code, for the TMS9995 and the TMS99105 too.

        *** Print every case; the library keeps R9 and R12
        *** @clobber R0-R9 R12
arith_ffp:
        dect    R10
        mov     R11, *R10       Push return address
        li      R9, cases
arith_ffp_loop:
        mov     *R9, R12
        jeq     return
        bl      *R12
        bl      @newline
        ai      R9, CASE_SIZE
        jmp     arith_ffp_loop
return:
        mov     *R10+, R11      Pop return address
        rt

        *** A case, which R9 points to: its routine below, and A and
        *** B, the high word first
CASE_A: equ     2
CASE_B: equ     6
CASE_SIZE:      equ     10

case_add:
        li      R0, hibyte('+')
        li      R12, FADD
        jmp     case_binary
case_sub:
        li      R0, hibyte('-')
        li      R12, FSUB
        jmp     case_binary
case_mul:
        li      R0, hibyte('*')
        li      R12, FMUL
        jmp     case_binary
case_div:
        li      R0, hibyte('/')
        li      R12, FDIV
        *** "A op B = result"
case_binary:
        dect    R10
        mov     R11, *R10       Push return address
        bl      @print_expr
        bl      @load_ab
        bl      *R12
        *** " = R0:R1", and return
print_result:
        bl      @print_equal
        bl      @put_hex32
        jmp     return

        *** "A rel B"
case_cmp:
        dect    R10
        mov     R11, *R10       Push return address
        bl      @load_ab
        bl      @FCMP
        jeq     case_cmp_eq
        jgt     case_cmp_gt
        li      R0, hibyte('<')
        jmp     case_cmp_out
case_cmp_gt:
        li      R0, hibyte('>')
        jmp     case_cmp_out
case_cmp_eq:
        li      R0, hibyte('=')
case_cmp_out:
        bl      @print_expr
        jmp     return

        *** "float word = result"
case_flti:
        dect    R10
        mov     R11, *R10       Push return address
        li      R2, str_float
        bl      @puts
        mov     @CASE_A+2(R9), R0
        bl      @put_hex16
        mov     @CASE_A+2(R9), R1
        bl      @FLTI
        jmp     print_result
        *** "float long = result"
case_fltl:
        dect    R10
        mov     R11, *R10       Push return address
        li      R2, str_float
        bl      @print_str_a
        bl      @FLTL
        jmp     print_result
        *** "int A = word"
case_fixi:
        dect    R10
        mov     R11, *R10       Push return address
        li      R2, str_int
        bl      @print_str_a
        bl      @FIXI
        bl      @print_equal
        mov     R1, R0
        bl      @put_hex16
        jmp     return
        *** "long A = long"
case_fixl:
        dect    R10
        mov     R11, *R10       Push return address
        li      R2, str_long
        bl      @print_str_a
        bl      @FIXL
        jmp     print_result

        *** Print "A op B"
        *** @param R0 op
        *** @clobber R0-R4
print_expr:
        dect    R10
        mov     R11, *R10       Push return address
        dect    R10
        mov     R0, *R10        Push op
        bl      @load_ab
        bl      @put_hex32
        bl      @putspace
        mov     *R10+, R0       Pop op
        bl      @putchar
        bl      @putspace
        mov     @CASE_B(R9), R0
        mov     @CASE_B+2(R9), R1
        bl      @put_hex32
        mov     *R10+, R11      Pop return address
        rt

        *** Print a string and A, and load the operands
        *** @param R2 string
        *** @return R0:R1 A
        *** @return R2:R3 B
print_str_a:
        dect    R10
        mov     R11, *R10       Push return address
        bl      @puts
        bl      @load_ab
        bl      @put_hex32
        mov     *R10+, R11      Pop return address
        *** Load the operands
        *** @return R0:R1 A
        *** @return R2:R3 B
load_ab:
        mov     @CASE_A(R9), R0
        mov     @CASE_A+2(R9), R1
        mov     @CASE_B(R9), R2
        mov     @CASE_B+2(R9), R3
        rt

        *** Print " = "
print_equal:
        dect    R10
        mov     R11, *R10       Push return address
        dect    R10
        mov     R0, *R10        Push R0
        bl      @putspace
        li      R0, hibyte('=')
        bl      @putchar
        bl      @putspace
        mov     *R10+, R0       Pop R0
        mov     *R10+, R11      Pop return address
        rt

        *** Print a NUL-terminated string
        *** @param R2 string
        *** @clobber R0 R2
puts:
        dect    R10
        mov     R11, *R10       Push return address
puts_loop:
        movb    *R2+, R0
        jeq     puts_end
        bl      @putchar
        jmp     puts_loop
puts_end:
        mov     *R10+, R11      Pop return address
        rt

        *** Print uint32_t in hex
        *** @param R0:R1 value
        *** @clobber R0 R2-R4
put_hex32:
        dect    R10
        mov     R11, *R10       Push return address
        bl      @put_hex16
        mov     R1, R0
        mov     *R10+, R11      Pop return address
        *** Print uint16_t in hex
        *** @param R0 value
        *** @clobber R0 R2-R4
put_hex16:
        dect    R10
        mov     R11, *R10       Push return address
        mov     R0, R2
        li      R3, 4           digits
put_hex_loop:
        src     R2, 12          the top digit to the low 4 bits
        mov     R2, R4
        andi    R4, >000F
        movb    @hex_digits(R4), R0
        bl      @putchar
        dec     R3
        jne     put_hex_loop
        mov     *R10+, R11      Pop return address
        rt

newline:
        dect    R10
        mov     R11, *R10       Push return address
        li      R0, hibyte(>0D)
        bl      @putchar
        li      R0, hibyte(>0A)
        bl      @putchar
        mov     *R10+, R11      Pop return address
        rt

putspace:
        li      R0, hibyte(' ')
putchar:
        dect    R10
        mov     R1, *R10        Push R1
putchar_loop:
        movb    @ACIA_status, R1
        andi    R1, hibyte(TDRE_bm)
        jeq     putchar_loop
        movb    R0, @ACIA_data
        mov     *R10+, R1       Pop R1
        rt

hex_digits:
        text    '0123456789ABCDEF'
str_float:
        text    'float '
        byte    0
str_int:
        text    'int '
        byte    0
str_long:
        text    'long '
        byte    0

        even
cases:
        data    case_add, >3FC0, >0000, >4010, >0000   1.5 + 2.25
        data    case_add, >3FC0, >0000, >C010, >0000   1.5 + -2.25
        data    case_add, >BFC0, >0000, >C010, >0000
        data    case_add, >4010, >0000, >BFC0, >0000
        data    case_add, >3FC0, >0000, >BFC0, >0000   equal and opposite: +0
        data    case_add, >0000, >0000, >C010, >0000
        data    case_add, >C010, >0000, >0000, >0000
        data    case_add, >8000, >0000, >8000, >0000   A=B=-0: +0
        data    case_add, >3FFF, >FFFF, >3F80, >0001   a carry out
        data    case_add, >3F80, >0000, >3B80, >8081   aligned by 8 bits
        data    case_add, >3F80, >0000, >3780, >8081   by 16
        data    case_add, >3F80, >0000, >3380, >0000   by 24: too small to count
        data    case_add, >3F80, >0000, >3C7F, >FFFF   by 7
        data    case_add, >4640, >E6B7, >42F6, >E979   12345.678 + 123.456
        data    case_add, >4640, >E6B7, >C2F6, >E979
        data    case_add, >3F80, >0001, >BF80, >0000   all but the last bit cancel
        data    case_add, >7F7F, >FFFF, >7F7F, >FFFF   overflow
        data    case_add, >FF7F, >FFFF, >FF00, >0000
        data    case_add, >0080, >0001, >8080, >0000   underflow
        data    case_sub, >3FC0, >0000, >4010, >0000
        data    case_sub, >4010, >0000, >3FC0, >0000
        data    case_sub, >BFC0, >0000, >4010, >0000
        data    case_sub, >4049, >0FDB, >402D, >F854   pi - e
        data    case_sub, >3F80, >0000, >3400, >0000   aligned by 23
        data    case_sub, >3F80, >0000, >3BFF, >FF00
        data    case_sub, >3F80, >8000, >3F80, >0001   7 bits cancel
        data    case_sub, >4049, >0FDB, >4049, >0FDB
        data    case_sub, >0000, >0000, >3FC0, >0000
        data    case_sub, >7F7F, >FFFF, >FF7F, >FFFF
        data    case_mul, >3FC0, >0000, >4020, >0000   1.5 * 2.5
        data    case_mul, >3FC0, >0000, >C020, >0000
        data    case_mul, >BFC0, >0000, >C020, >0000
        data    case_mul, >4049, >0FDB, >402D, >F854
        data    case_mul, >4049, >0FDB, >4049, >0FDB   a square
        data    case_mul, >C049, >0FDB, >C049, >0FDB
        data    case_mul, >3F80, >00FF, >3F80, >FF01   the low bytes count
        data    case_mul, >4640, >E6B7, >C2F6, >E97A
        data    case_mul, >3FFF, >FE00, >3FFF, >FE00
        data    case_mul, >0000, >0000, >C020, >0000
        data    case_mul, >C020, >0000, >8000, >0000
        data    case_mul, >7F00, >0000, >3FFF, >FFFF   just in range
        data    case_mul, >7F00, >0000, >4000, >0000   overflow
        data    case_mul, >7F00, >0000, >C000, >0000
        data    case_mul, >0080, >0000, >3F80, >0000   just in range
        data    case_mul, >8080, >0000, >3F00, >0000   underflow
        data    case_div, >40F0, >0000, >4020, >0000   7.5 / 2.5
        data    case_div, >3F80, >0000, >4040, >0000   1 / 3
        data    case_div, >BF80, >0000, >4040, >0000
        data    case_div, >C040, >0000, >BF80, >0000
        data    case_div, >4049, >0FDB, >402D, >F854
        data    case_div, >402D, >F854, >4049, >0FDB
        data    case_div, >4640, >E6B7, >C2F6, >E979
        data    case_div, >4049, >0FDB, >4049, >0FDB
        data    case_div, >3F80, >0000, >3FFF, >FFFF
        data    case_div, >0000, >0000, >C040, >0000
        data    case_div, >3F80, >0000, >0000, >0000   by zero: the largest
        data    case_div, >BF80, >0000, >0000, >0000
        data    case_div, >0000, >0000, >0000, >0000
        data    case_div, >7F00, >0000, >3F00, >0000   overflow
        data    case_div, >7F00, >0000, >BF00, >0000
        data    case_div, >0080, >0000, >3F80, >0000   just in range
        data    case_div, >0080, >0000, >C000, >0000   underflow
        data    case_cmp, >3FC0, >0000, >4020, >0000
        data    case_cmp, >4020, >0000, >3FC0, >0000
        data    case_cmp, >4020, >0000, >4020, >0000
        data    case_cmp, >C020, >0000, >BFC0, >0000
        data    case_cmp, >BFC0, >0000, >C020, >0000
        data    case_cmp, >C020, >0000, >C020, >0000
        data    case_cmp, >BFC0, >0000, >3FC0, >0000
        data    case_cmp, >3FC0, >0000, >BFC0, >0000
        data    case_cmp, >0000, >0000, >8000, >0000   0 = -0
        data    case_cmp, >0000, >0000, >BFC0, >0000
        data    case_cmp, >0000, >0000, >3FC0, >0000
        data    case_cmp, >3F80, >8000, >3F80, >7FFF   the low words decide
        data    case_cmp, >BF80, >8000, >BF80, >7FFF
        data    case_flti, >0000, >0000, 0, 0
        data    case_flti, >0000, >0001, 0, 0
        data    case_flti, >0000, >FFFF, 0, 0          A=-1
        data    case_flti, >0000, >012C, 0, 0          300
        data    case_flti, >0000, >7FFF, 0, 0
        data    case_flti, >0000, >8000, 0, 0          A=-32768
        data    case_flti, >0000, >3039, 0, 0          12345
        data    case_fltl, >0000, >0000, 0, 0
        data    case_fltl, >0000, >0001, 0, 0
        data    case_fltl, >FFFF, >FFFF, 0, 0
        data    case_fltl, >075B, >CD15, 0, 0          123456789
        data    case_fltl, >F8A4, >32EB, 0, 0          A=-123456789
        data    case_fltl, >7FFF, >FFFF, 0, 0
        data    case_fltl, >8000, >0000, 0, 0
        data    case_fltl, >0001, >2345, 0, 0
        data    case_fltl, >FFFF, >0000, 0, 0
        data    case_fixi, >0000, >0000, 0, 0
        data    case_fixi, >3F7F, >FFFF, 0, 0          just below 1
        data    case_fixi, >4020, >0000, 0, 0          2.5
        data    case_fixi, >C020, >0000, 0, 0
        data    case_fixi, >46FF, >FFFF, 0, 0          just below 32768
        data    case_fixi, >4700, >0000, 0, 0
        data    case_fixi, >4640, >E6B7, 0, 0          12345.678
        data    case_fixi, >C700, >0000, 0, 0          A=-32768
        data    case_fixi, >C780, >0000, 0, 0
        data    case_fixl, >3F7F, >FFFF, 0, 0
        data    case_fixl, >4020, >0000, 0, 0
        data    case_fixl, >C020, >0000, 0, 0
        data    case_fixl, >4CEB, >79A3, 0, 0          123456792
        data    case_fixl, >CCEB, >79A3, 0, 0
        data    case_fixl, >4780, >00FF, 0, 0          65537.99
        data    case_fixl, >C640, >E6B7, 0, 0
        data    case_fixl, >4EFF, >FFFF, 0, 0
        data    case_fixl, >4F00, >0000, 0, 0          2^31
        data    case_fixl, >CF00, >0000, 0, 0
        data    case_fixl, >CF80, >0000, 0, 0
        data    0
