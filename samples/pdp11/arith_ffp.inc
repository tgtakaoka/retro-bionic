;;; -*- mode: asm; mode: flyspell-prog; -*-
;;; Call every entry of our own fast floating point, ffp.asm, on the
;;; cases of ../arith/arith_ffp.py, and print the results as the hex of
;;; their bits, which must match ../arith/arith_ffp.golden.

;;; Print every case; the library keeps R4 and R5
;;; @clobber R0-R5
arith_ffp:
        mov     #cases, r5
arith_ffp_loop:
        mov     @r5, r4
        beq     arith_ffp_exit
        jsr     pc, @r4
        jsr     pc, newline
        add     #CASE_SIZE, r5
        br      arith_ffp_loop
arith_ffp_exit:
        rts     pc

;;; A case, which R5 points to: its routine below, and A and B, the high
;;; word first
CASE_A  =       2
CASE_B  =       6
CASE_SIZE =     12

case_add:
        movb    #'+, r0
        jsr     pc, print_load
        jsr     pc, ffpAdd
        br      print_result
case_sub:
        movb    #'-, r0
        jsr     pc, print_load
        jsr     pc, ffpSub
        br      print_result
case_mul:
        movb    #'*, r0
        jsr     pc, print_load
        jsr     pc, ffpMul
        br      print_result
case_div:
        movb    #'/, r0
        jsr     pc, print_load
        jsr     pc, ffpDiv
print_result:                   ; " = R0:R1"
        jsr     pc, print_equal
        jmp     put_hex32

case_cmp:                       ; "A rel B"
        jsr     pc, load_ab
        jsr     pc, ffpCmp
        beq     case_cmp_eq
        bgt     case_cmp_gt
        movb    #'<, r0
        br      print_expr
case_cmp_gt:
        movb    #'>, r0
        br      print_expr
case_cmp_eq:
        movb    #'=, r0

;;; Print "A op B"
;;; @param R0 op
;;; @clobber R0-R3
print_expr:
        mov     r0, -(sp)
        jsr     pc, load_ab
        jsr     pc, put_hex32
        jsr     pc, putspace
        mov     (sp)+, r0
        jsr     pc, putchar
        jsr     pc, putspace
        mov     CASE_B(r5), r0
        mov     CASE_B+2(r5), r1
        jmp     put_hex32

case_flti:                      ; "float word = result"
        mov     #str_float, r1
        jsr     pc, puts
        mov     CASE_A+2(r5), r0
        jsr     pc, put_hex16
        mov     CASE_A+2(r5), r1
        jsr     pc, ffpFlti
        br      print_result
case_fltl:                      ; "float long = result"
        mov     #str_float, r1
        jsr     pc, print_str_a
        jsr     pc, ffpFltl
        br      print_result
case_fixi:                      ; "int A = word"
        mov     #str_int, r1
        jsr     pc, print_str_a
        jsr     pc, ffpFixi
        jsr     pc, print_equal
        mov     r1, r0
        jmp     put_hex16
case_fixl:                      ; "long A = long"
        mov     #str_long, r1
        jsr     pc, print_str_a
        jsr     pc, ffpFixl
        jmp     print_result

;;; Print "A op B", and load the operands
;;; @param R0 op
;;; @return R0:R1 A
;;; @return R2:R3 B
print_load:
        jsr     pc, print_expr
;;; Load the operands
;;; @return R0:R1 A
;;; @return R2:R3 B
load_ab:
        mov     CASE_A(r5), r0
        mov     CASE_A+2(r5), r1
        mov     CASE_B(r5), r2
        mov     CASE_B+2(r5), r3
        rts     pc

;;; Print a string and A, and load the operands
;;; @param R1 string
;;; @return R0:R1 A
;;; @return R2:R3 B
print_str_a:
        jsr     pc, puts
        jsr     pc, load_ab
        jsr     pc, put_hex32
        br      load_ab

;;; Print " = "
print_equal:
        mov     r0, -(sp)
        jsr     pc, putspace
        movb    #'=, r0
        jsr     pc, putchar
        jsr     pc, putspace
        mov     (sp)+, r0
        rts     pc

;;; Print a NUL-terminated string
;;; @param R1 string
;;; @clobber R0 R1
puts:
        movb    (r1)+, r0
        beq     puts_end
        jsr     pc, putchar
        br      puts
puts_end:
        rts     pc

;;; Print uint32_t in hex
;;; @param R0:R1 value
;;; @clobber R0
put_hex32:
        jsr     pc, put_hex16
        mov     r1, r0
;;; Print uint16_t in hex
;;; @param R0 value
;;; @clobber R0
put_hex16:
        mov     r0, -(sp)
        swab    r0
        jsr     pc, put_hex8
        mov     (sp)+, r0
put_hex8:
        mov     r0, -(sp)
        asr     r0
        asr     r0
        asr     r0
        asr     r0
        jsr     pc, put_hex4
        mov     (sp)+, r0
put_hex4:
        bic     #^C17, r0
        add     #'0, r0
        cmp     r0, #'9
        blos    put_hex4_out
        add     #'A-'9-1, r0
put_hex4_out:
        jmp     putchar

str_float:      .byte   'f, 'l, 'o, 'a, 't, ' , 0
str_int:        .byte   'i, 'n, 't, ' , 0
str_long:       .byte   'l, 'o, 'n, 'g, ' , 0

        .even
cases:
        .word   case_add, 0x3FC0, 0x0000, 0x4010, 0x0000 ; 1.5 + 2.25
        .word   case_add, 0x3FC0, 0x0000, 0xC010, 0x0000 ; 1.5 + -2.25
        .word   case_add, 0xBFC0, 0x0000, 0xC010, 0x0000
        .word   case_add, 0x4010, 0x0000, 0xBFC0, 0x0000
        .word   case_add, 0x3FC0, 0x0000, 0xBFC0, 0x0000 ; equal and opposite: +0
        .word   case_add, 0x0000, 0x0000, 0xC010, 0x0000
        .word   case_add, 0xC010, 0x0000, 0x0000, 0x0000
        .word   case_add, 0x8000, 0x0000, 0x8000, 0x0000 ; -0 + -0: +0
        .word   case_add, 0x3FFF, 0xFFFF, 0x3F80, 0x0001 ; a carry out
        .word   case_add, 0x3F80, 0x0000, 0x3B80, 0x8081 ; aligned by 8 bits
        .word   case_add, 0x3F80, 0x0000, 0x3780, 0x8081 ; by 16
        .word   case_add, 0x3F80, 0x0000, 0x3380, 0x0000 ; by 24: too small to count
        .word   case_add, 0x3F80, 0x0000, 0x3C7F, 0xFFFF ; by 7
        .word   case_add, 0x4640, 0xE6B7, 0x42F6, 0xE979 ; 12345.678 + 123.456
        .word   case_add, 0x4640, 0xE6B7, 0xC2F6, 0xE979
        .word   case_add, 0x3F80, 0x0001, 0xBF80, 0x0000 ; all but the last bit cancel
        .word   case_add, 0x7F7F, 0xFFFF, 0x7F7F, 0xFFFF ; overflow
        .word   case_add, 0xFF7F, 0xFFFF, 0xFF00, 0x0000
        .word   case_add, 0x0080, 0x0001, 0x8080, 0x0000 ; underflow
        .word   case_sub, 0x3FC0, 0x0000, 0x4010, 0x0000
        .word   case_sub, 0x4010, 0x0000, 0x3FC0, 0x0000
        .word   case_sub, 0xBFC0, 0x0000, 0x4010, 0x0000
        .word   case_sub, 0x4049, 0x0FDB, 0x402D, 0xF854 ; pi - e
        .word   case_sub, 0x3F80, 0x0000, 0x3400, 0x0000 ; aligned by 23
        .word   case_sub, 0x3F80, 0x0000, 0x3BFF, 0xFF00
        .word   case_sub, 0x3F80, 0x8000, 0x3F80, 0x0001 ; 7 bits cancel
        .word   case_sub, 0x4049, 0x0FDB, 0x4049, 0x0FDB
        .word   case_sub, 0x0000, 0x0000, 0x3FC0, 0x0000
        .word   case_sub, 0x7F7F, 0xFFFF, 0xFF7F, 0xFFFF
        .word   case_mul, 0x3FC0, 0x0000, 0x4020, 0x0000 ; 1.5 * 2.5
        .word   case_mul, 0x3FC0, 0x0000, 0xC020, 0x0000
        .word   case_mul, 0xBFC0, 0x0000, 0xC020, 0x0000
        .word   case_mul, 0x4049, 0x0FDB, 0x402D, 0xF854
        .word   case_mul, 0x4049, 0x0FDB, 0x4049, 0x0FDB ; a square
        .word   case_mul, 0xC049, 0x0FDB, 0xC049, 0x0FDB
        .word   case_mul, 0x3F80, 0x00FF, 0x3F80, 0xFF01 ; the low bytes count
        .word   case_mul, 0x4640, 0xE6B7, 0xC2F6, 0xE97A
        .word   case_mul, 0x3FFF, 0xFE00, 0x3FFF, 0xFE00
        .word   case_mul, 0x0000, 0x0000, 0xC020, 0x0000
        .word   case_mul, 0xC020, 0x0000, 0x8000, 0x0000
        .word   case_mul, 0x7F00, 0x0000, 0x3FFF, 0xFFFF ; just in range
        .word   case_mul, 0x7F00, 0x0000, 0x4000, 0x0000 ; overflow
        .word   case_mul, 0x7F00, 0x0000, 0xC000, 0x0000
        .word   case_mul, 0x0080, 0x0000, 0x3F80, 0x0000 ; just in range
        .word   case_mul, 0x8080, 0x0000, 0x3F00, 0x0000 ; underflow
        .word   case_div, 0x40F0, 0x0000, 0x4020, 0x0000 ; 7.5 / 2.5
        .word   case_div, 0x3F80, 0x0000, 0x4040, 0x0000 ; 1 / 3
        .word   case_div, 0xBF80, 0x0000, 0x4040, 0x0000
        .word   case_div, 0xC040, 0x0000, 0xBF80, 0x0000
        .word   case_div, 0x4049, 0x0FDB, 0x402D, 0xF854
        .word   case_div, 0x402D, 0xF854, 0x4049, 0x0FDB
        .word   case_div, 0x4640, 0xE6B7, 0xC2F6, 0xE979
        .word   case_div, 0x4049, 0x0FDB, 0x4049, 0x0FDB
        .word   case_div, 0x3F80, 0x0000, 0x3FFF, 0xFFFF
        .word   case_div, 0x0000, 0x0000, 0xC040, 0x0000
        .word   case_div, 0x3F80, 0x0000, 0x0000, 0x0000 ; by zero: the largest
        .word   case_div, 0xBF80, 0x0000, 0x0000, 0x0000
        .word   case_div, 0x0000, 0x0000, 0x0000, 0x0000
        .word   case_div, 0x7F00, 0x0000, 0x3F00, 0x0000 ; overflow
        .word   case_div, 0x7F00, 0x0000, 0xBF00, 0x0000
        .word   case_div, 0x0080, 0x0000, 0x3F80, 0x0000 ; just in range
        .word   case_div, 0x0080, 0x0000, 0xC000, 0x0000 ; underflow
        .word   case_cmp, 0x3FC0, 0x0000, 0x4020, 0x0000
        .word   case_cmp, 0x4020, 0x0000, 0x3FC0, 0x0000
        .word   case_cmp, 0x4020, 0x0000, 0x4020, 0x0000
        .word   case_cmp, 0xC020, 0x0000, 0xBFC0, 0x0000
        .word   case_cmp, 0xBFC0, 0x0000, 0xC020, 0x0000
        .word   case_cmp, 0xC020, 0x0000, 0xC020, 0x0000
        .word   case_cmp, 0xBFC0, 0x0000, 0x3FC0, 0x0000
        .word   case_cmp, 0x3FC0, 0x0000, 0xBFC0, 0x0000
        .word   case_cmp, 0x0000, 0x0000, 0x8000, 0x0000 ; 0 = -0
        .word   case_cmp, 0x0000, 0x0000, 0xBFC0, 0x0000
        .word   case_cmp, 0x0000, 0x0000, 0x3FC0, 0x0000
        .word   case_cmp, 0x3F80, 0x8000, 0x3F80, 0x7FFF ; the low words decide
        .word   case_cmp, 0xBF80, 0x8000, 0xBF80, 0x7FFF
        .word   case_flti, 0x0000, 0x0000, 0, 0
        .word   case_flti, 0x0000, 0x0001, 0, 0
        .word   case_flti, 0x0000, 0xFFFF, 0, 0         ; -1
        .word   case_flti, 0x0000, 0x012C, 0, 0         ; 300
        .word   case_flti, 0x0000, 0x7FFF, 0, 0
        .word   case_flti, 0x0000, 0x8000, 0, 0         ; -32768
        .word   case_flti, 0x0000, 0x3039, 0, 0         ; 12345
        .word   case_fltl, 0x0000, 0x0000, 0, 0
        .word   case_fltl, 0x0000, 0x0001, 0, 0
        .word   case_fltl, 0xFFFF, 0xFFFF, 0, 0
        .word   case_fltl, 0x075B, 0xCD15, 0, 0         ; 123456789
        .word   case_fltl, 0xF8A4, 0x32EB, 0, 0         ; -123456789
        .word   case_fltl, 0x7FFF, 0xFFFF, 0, 0
        .word   case_fltl, 0x8000, 0x0000, 0, 0
        .word   case_fltl, 0x0001, 0x2345, 0, 0
        .word   case_fltl, 0xFFFF, 0x0000, 0, 0
        .word   case_fixi, 0x0000, 0x0000, 0, 0
        .word   case_fixi, 0x3F7F, 0xFFFF, 0, 0         ; just below 1
        .word   case_fixi, 0x4020, 0x0000, 0, 0         ; 2.5
        .word   case_fixi, 0xC020, 0x0000, 0, 0
        .word   case_fixi, 0x46FF, 0xFFFF, 0, 0         ; just below 32768
        .word   case_fixi, 0x4700, 0x0000, 0, 0
        .word   case_fixi, 0x4640, 0xE6B7, 0, 0         ; 12345.678
        .word   case_fixi, 0xC700, 0x0000, 0, 0         ; -32768
        .word   case_fixi, 0xC780, 0x0000, 0, 0
        .word   case_fixl, 0x3F7F, 0xFFFF, 0, 0
        .word   case_fixl, 0x4020, 0x0000, 0, 0
        .word   case_fixl, 0xC020, 0x0000, 0, 0
        .word   case_fixl, 0x4CEB, 0x79A3, 0, 0         ; 123456792
        .word   case_fixl, 0xCCEB, 0x79A3, 0, 0
        .word   case_fixl, 0x4780, 0x00FF, 0, 0         ; 65537.99
        .word   case_fixl, 0xC640, 0xE6B7, 0, 0
        .word   case_fixl, 0x4EFF, 0xFFFF, 0, 0
        .word   case_fixl, 0x4F00, 0x0000, 0, 0         ; 2^31
        .word   case_fixl, 0xCF00, 0x0000, 0, 0
        .word   case_fixl, 0xCF80, 0x0000, 0, 0
        .word   0
