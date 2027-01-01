;;; -*- mode: asm; mode: flyspell-prog; -*-
;;; Call every entry of our own fast floating point, ffp.asm, on the
;;; cases of ../arith/arith_ffp.py, and print the results as the hex of
;;; their bits, which must match ../arith/arith_ffp.golden.

;;; Print every case; the library leaves R8 and R9 alone
;;; @clobber R0-R9
arith_ffp:
        mov.l   #cases, r8
arith_ffp_loop:
        mov.l   @r8, r9
        beq     arith_ffp_exit
        jsr     @r9
        bsr     newline
        add.l   #CASE_SIZE, r8
        bra     arith_ffp_loop
arith_ffp_exit:
        rts

;;; A case, which R8 points to: its routine below, and A and B
CASE_A:         equ     4
CASE_B:         equ     8
CASE_SIZE:      equ     12

        align   2
case_add:
        mov.b   #'+', r0
        mov.l   #FADD, r9
        bra     case_binary
        align   2
case_sub:
        mov.b   #'-', r0
        mov.l   #FSUB, r9
        bra     case_binary
        align   2
case_mul:
        mov.b   #'*', r0
        mov.l   #FMUL, r9
        bra     case_binary
        align   2
case_div:
        mov.b   #'/', r0
        mov.l   #FDIV, r9
case_binary:                    ; "A op B = result"
        bsr     print_expr
        bsr     load_ab
        jsr     @r9
print_result:
        bsr     print_equal
        bra     put_hex32

        align   2
case_cmp:                       ; "A rel B"
        bsr     load_ab
        bsr     FCMP
        blt     case_cmp_lt
        beq     case_cmp_eq
        mov.b   #'>', r0
        bra     print_expr
case_cmp_lt:
        mov.b   #'<', r0
        bra     print_expr
case_cmp_eq:
        mov.b   #'=', r0

;;; Print "A op B"
;;; @param R0 op
;;; @clobber R0 R3 R5
print_expr:
        mov.w   r0, @-sp
        mov.l   @(CASE_A,r8), r3
        bsr     put_hex32
        mov.b   #' ', r0
        bsr     putchar
        mov.w   @sp+, r0
        bsr     putchar
        mov.b   #' ', r0
        bsr     putchar
        mov.l   @(CASE_B,r8), r3
        bra     put_hex32

        align   2
case_flti:                      ; "float word = result"
        mov.l   #str_float, r1
        bsr     puts
        mov.l   @(CASE_A,r8), r3
        bsr     put_hex16
        bsr     load_ab
        bsr     FLTI
        bra     print_result
        align   2
case_fltl:                      ; "float long = result"
        mov.l   #str_float, r1
        bsr     print_str_a
        bsr     FLTL
        bra     print_result
        align   2
case_fixi:                      ; "int A = word"
        mov.l   #str_int, r1
        bsr     print_str_a
        bsr     FIXI
        bsr     print_equal
        bra     put_hex16
        align   2
case_fixl:                      ; "long A = long"
        mov.l   #str_long, r1
        bsr     print_str_a
        bsr     FIXL
        bra     print_result

;;; Print a string and A, and load the operands
;;; @param R1 string
;;; @return R0 A
;;; @return R1 B
;;; @clobber R3 R5
        align   2
print_str_a:
        bsr     puts
        mov.l   @(CASE_A,r8), r3
        bsr     put_hex32

;;; Load the operands
;;; @return R0 A
;;; @return R1 B
load_ab:
        mov.l   @(CASE_A,r8), r0
        mov.l   @(CASE_B,r8), r1
        rts

;;; Print " = "
;;; @param R0 result
;;; @return R3 result
        align   2
print_equal:
        mov.l   r0, r3
        mov.b   #' ', r0
        bsr     putchar
        mov.b   #'=', r0
        bsr     putchar
        mov.b   #' ', r0
        bra     putchar

;;; Print R3's low word as 4 hex digits
;;; @clobber R0 R3 R5
        align   2
put_hex16:
        swap.w  r3
        mov.b   #4, r5
        bra     put_hex_loop

str_float:      .data.b 'f', 'l', 'o', 'a', 't', ' ', 0
str_int:        .data.b 'i', 'n', 't', ' ', 0
str_long:       .data.b 'l', 'o', 'n', 'g', ' ', 0

        align   2
cases:
        .data.l case_add, $3FC00000, $40100000  ; 1.5 + 2.25
        .data.l case_add, $3FC00000, $C0100000  ; 1.5 + -2.25
        .data.l case_add, $BFC00000, $C0100000
        .data.l case_add, $40100000, $BFC00000
        .data.l case_add, $3FC00000, $BFC00000  ; equal and opposite: +0
        .data.l case_add, $00000000, $C0100000
        .data.l case_add, $C0100000, $00000000
        .data.l case_add, $80000000, $80000000  ; -0 + -0: +0
        .data.l case_add, $3FFFFFFF, $3F800001  ; a carry out
        .data.l case_add, $3F800000, $3B808081  ; aligned by 8 bits
        .data.l case_add, $3F800000, $37808081  ; by 16
        .data.l case_add, $3F800000, $33800000  ; by 24: too small to count
        .data.l case_add, $3F800000, $3C7FFFFF  ; by 7
        .data.l case_add, $4640E6B7, $42F6E979  ; 12345.678 + 123.456
        .data.l case_add, $4640E6B7, $C2F6E979
        .data.l case_add, $3F800001, $BF800000  ; all but the last bit cancel
        .data.l case_add, $7F7FFFFF, $7F7FFFFF  ; overflow
        .data.l case_add, $FF7FFFFF, $FF000000
        .data.l case_add, $00800001, $80800000  ; underflow
        .data.l case_sub, $3FC00000, $40100000
        .data.l case_sub, $40100000, $3FC00000
        .data.l case_sub, $BFC00000, $40100000
        .data.l case_sub, $40490FDB, $402DF854  ; pi - e
        .data.l case_sub, $3F800000, $34000000  ; aligned by 23
        .data.l case_sub, $3F800000, $3BFFFF00
        .data.l case_sub, $3F808000, $3F800001  ; 7 bits cancel
        .data.l case_sub, $40490FDB, $40490FDB
        .data.l case_sub, $00000000, $3FC00000
        .data.l case_sub, $7F7FFFFF, $FF7FFFFF
        .data.l case_mul, $3FC00000, $40200000  ; 1.5 * 2.5
        .data.l case_mul, $3FC00000, $C0200000
        .data.l case_mul, $BFC00000, $C0200000
        .data.l case_mul, $40490FDB, $402DF854
        .data.l case_mul, $40490FDB, $40490FDB  ; a square
        .data.l case_mul, $C0490FDB, $C0490FDB
        .data.l case_mul, $3F8000FF, $3F80FF01  ; the low bytes count
        .data.l case_mul, $4640E6B7, $C2F6E97A
        .data.l case_mul, $3FFFFE00, $3FFFFE00
        .data.l case_mul, $00000000, $C0200000
        .data.l case_mul, $C0200000, $80000000
        .data.l case_mul, $7F000000, $3FFFFFFF  ; just in range
        .data.l case_mul, $7F000000, $40000000  ; overflow
        .data.l case_mul, $7F000000, $C0000000
        .data.l case_mul, $00800000, $3F800000  ; just in range
        .data.l case_mul, $80800000, $3F000000  ; underflow
        .data.l case_div, $40F00000, $40200000  ; 7.5 / 2.5
        .data.l case_div, $3F800000, $40400000  ; 1 / 3
        .data.l case_div, $BF800000, $40400000
        .data.l case_div, $C0400000, $BF800000
        .data.l case_div, $40490FDB, $402DF854
        .data.l case_div, $402DF854, $40490FDB
        .data.l case_div, $4640E6B7, $C2F6E979
        .data.l case_div, $40490FDB, $40490FDB
        .data.l case_div, $3F800000, $3FFFFFFF
        .data.l case_div, $00000000, $C0400000
        .data.l case_div, $3F800000, $00000000  ; by zero: the largest
        .data.l case_div, $BF800000, $00000000
        .data.l case_div, $00000000, $00000000
        .data.l case_div, $7F000000, $3F000000  ; overflow
        .data.l case_div, $7F000000, $BF000000
        .data.l case_div, $00800000, $3F800000  ; just in range
        .data.l case_div, $00800000, $C0000000  ; underflow
        .data.l case_cmp, $3FC00000, $40200000
        .data.l case_cmp, $40200000, $3FC00000
        .data.l case_cmp, $40200000, $40200000
        .data.l case_cmp, $C0200000, $BFC00000
        .data.l case_cmp, $BFC00000, $C0200000
        .data.l case_cmp, $C0200000, $C0200000
        .data.l case_cmp, $BFC00000, $3FC00000
        .data.l case_cmp, $3FC00000, $BFC00000
        .data.l case_cmp, $00000000, $80000000  ; 0 = -0
        .data.l case_cmp, $00000000, $BFC00000
        .data.l case_cmp, $00000000, $3FC00000
        .data.l case_cmp, $3F808000, $3F807FFF  ; the low words decide
        .data.l case_cmp, $BF808000, $BF807FFF
        .data.l case_flti, $00000000, 0
        .data.l case_flti, $00000001, 0
        .data.l case_flti, $0000FFFF, 0         ; -1
        .data.l case_flti, $0000012C, 0         ; 300
        .data.l case_flti, $00007FFF, 0
        .data.l case_flti, $00008000, 0         ; -32768
        .data.l case_flti, $00003039, 0         ; 12345
        .data.l case_fltl, $00000000, 0
        .data.l case_fltl, $00000001, 0
        .data.l case_fltl, $FFFFFFFF, 0
        .data.l case_fltl, $075BCD15, 0         ; 123456789
        .data.l case_fltl, $F8A432EB, 0         ; -123456789
        .data.l case_fltl, $7FFFFFFF, 0
        .data.l case_fltl, $80000000, 0
        .data.l case_fltl, $00012345, 0
        .data.l case_fltl, $FFFF0000, 0
        .data.l case_fixi, $00000000, 0
        .data.l case_fixi, $3F7FFFFF, 0         ; just below 1
        .data.l case_fixi, $40200000, 0         ; 2.5
        .data.l case_fixi, $C0200000, 0
        .data.l case_fixi, $46FFFFFF, 0         ; just below 32768
        .data.l case_fixi, $47000000, 0
        .data.l case_fixi, $4640E6B7, 0         ; 12345.678
        .data.l case_fixi, $C7000000, 0         ; -32768
        .data.l case_fixi, $C7800000, 0
        .data.l case_fixl, $3F7FFFFF, 0
        .data.l case_fixl, $40200000, 0
        .data.l case_fixl, $C0200000, 0
        .data.l case_fixl, $4CEB79A3, 0         ; 123456792
        .data.l case_fixl, $CCEB79A3, 0
        .data.l case_fixl, $478000FF, 0         ; 65537.99
        .data.l case_fixl, $C640E6B7, 0
        .data.l case_fixl, $4EFFFFFF, 0
        .data.l case_fixl, $4F000000, 0         ; 2^31
        .data.l case_fixl, $CF000000, 0
        .data.l case_fixl, $CF800000, 0
        .data.l 0
