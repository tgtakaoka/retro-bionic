;;; -*- mode: asm; mode: flyspell-prog; -*-
;;; Call every entry of our own fast floating point, ffp.asm, on the
;;; cases of ../arith/arith_ffp.py, and print the results as the hex of
;;; their bits, which must match ../arith/arith_ffp.golden.

;;; Print every case
;;; @clobber R0-R6
arith_ffp:
        mov.w   #cases, r6
arith_ffp_loop:
        mov.w   @r6, r0
        beq     arith_ffp_exit
        mov.w   r6, @-sp        ; the library changes R2-R6
        jsr     @r0
        bsr     newline
        mov.w   @sp+, r6
        add.w   #CASE_SIZE, r6
        bra     arith_ffp_loop
arith_ffp_exit:
        rts

;;; A case, which R6 points to: its routine below, and A and B, the high
;;; word first
CASE_A:         equ     2
CASE_B:         equ     6
CASE_SIZE:      equ     10

case_add:
        mov.w   #"+", r0
        mov.w   #FADD, r4
        bra     case_binary
case_sub:
        mov.w   #"-", r0
        mov.w   #FSUB, r4
        bra     case_binary
case_mul:
        mov.w   #"*", r0
        mov.w   #FMUL, r4
        bra     case_binary
case_div:
        mov.w   #"/", r0
        mov.w   #FDIV, r4
case_binary:                    ; "A op B = result"
        bsr     print_expr
        bsr     load_ab
        jsr     @r4
print_result:
        bsr     print_equal
        bra     put_hex32

case_cmp:                       ; "A rel B"
        bsr     load_ab
        bsr     FCMP
        blt     case_cmp_lt
        beq     case_cmp_eq
        mov.w   #">", r0
        bra     print_expr
case_cmp_lt:
        mov.w   #"<", r0
        bra     print_expr
case_cmp_eq:
        mov.w   #"=", r0

;;; Print "A op B"
;;; @param R0 op
;;; @clobber R0-R3
print_expr:
        mov.w   r0, @-sp
        bsr     load_ab
        bsr     put_hex32
        mov.b   #" ", r0
        bsr     putchar
        mov.w   @sp+, r0
        bsr     putchar
        mov.b   #" ", r0
        bsr     putchar
        mov.w   @(CASE_B,r6), r0
        mov.w   @(CASE_B+2,r6), r1
        bra     put_hex32

case_flti:                      ; "float word = result"
        mov.w   #str_float, r2
        bsr     puts
        mov.w   @(CASE_A+2,r6), r0
        bsr     put_hex16
        mov.w   @(CASE_A+2,r6), r1
        bsr     FLTI
        bra     print_result
case_fltl:                      ; "float long = result"
        mov.w   #str_float, r2
        bsr     print_str_a
        bsr     FLTL
        bra     print_result
case_fixi:                      ; "int A = word"
        mov.w   #str_int, r2
        bsr     print_str_a
        bsr     FIXI
        bsr     print_equal
        mov.w   r1, r0
        bra     put_hex16
case_fixl:                      ; "long A = long"
        mov.w   #str_long, r2
        bsr     print_str_a
        bsr     FIXL
        bra     print_result

;;; Print a string and A, and load the operands
;;; @param R2 string
;;; @return R0:R1 A
;;; @return R2:R3 B
print_str_a:
        bsr     puts
        bsr     load_ab
        bsr     put_hex32

;;; Load the operands
;;; @return R0:R1 A
;;; @return R2:R3 B
load_ab:
        mov.w   @(CASE_A,r6), r0
        mov.w   @(CASE_A+2,r6), r1
        mov.w   @(CASE_B,r6), r2
        mov.w   @(CASE_B+2,r6), r3
        rts

;;; Print " = "
print_equal:
        mov.w   r0, @-sp
        mov.b   #" ", r0
        bsr     putchar
        mov.b   #"=", r0
        bsr     putchar
        mov.b   #" ", r0
        bsr     putchar
        mov.w   @sp+, r0
        rts

;;; Print uint32_t in hex
;;; @param R0:R1 value
;;; @clobber R0
put_hex32:
        bsr     put_hex16
        mov.w   r1, r0
        bra     put_hex16

str_float:      .sdata  "float "
                .data.b 0
str_int:        .sdata  "int "
                .data.b 0
str_long:       .sdata  "long "
                .data.b 0

        align   2
cases:
        .data.w case_add, $3FC0, $0000, $4010, $0000    ; 1.5 + 2.25
        .data.w case_add, $3FC0, $0000, $C010, $0000    ; 1.5 + -2.25
        .data.w case_add, $BFC0, $0000, $C010, $0000
        .data.w case_add, $4010, $0000, $BFC0, $0000
        .data.w case_add, $3FC0, $0000, $BFC0, $0000    ; equal and opposite: +0
        .data.w case_add, $0000, $0000, $C010, $0000
        .data.w case_add, $C010, $0000, $0000, $0000
        .data.w case_add, $8000, $0000, $8000, $0000    ; -0 + -0: +0
        .data.w case_add, $3FFF, $FFFF, $3F80, $0001    ; a carry out
        .data.w case_add, $3F80, $0000, $3B80, $8081    ; aligned by 8 bits
        .data.w case_add, $3F80, $0000, $3780, $8081    ; by 16
        .data.w case_add, $3F80, $0000, $3380, $0000    ; by 24: too small to count
        .data.w case_add, $3F80, $0000, $3C7F, $FFFF    ; by 7
        .data.w case_add, $4640, $E6B7, $42F6, $E979    ; 12345.678 + 123.456
        .data.w case_add, $4640, $E6B7, $C2F6, $E979
        .data.w case_add, $3F80, $0001, $BF80, $0000    ; all but the last bit cancel
        .data.w case_add, $7F7F, $FFFF, $7F7F, $FFFF    ; overflow
        .data.w case_add, $FF7F, $FFFF, $FF00, $0000
        .data.w case_add, $0080, $0001, $8080, $0000    ; underflow
        .data.w case_sub, $3FC0, $0000, $4010, $0000
        .data.w case_sub, $4010, $0000, $3FC0, $0000
        .data.w case_sub, $BFC0, $0000, $4010, $0000
        .data.w case_sub, $4049, $0FDB, $402D, $F854    ; pi - e
        .data.w case_sub, $3F80, $0000, $3400, $0000    ; aligned by 23
        .data.w case_sub, $3F80, $0000, $3BFF, $FF00
        .data.w case_sub, $3F80, $8000, $3F80, $0001    ; 7 bits cancel
        .data.w case_sub, $4049, $0FDB, $4049, $0FDB
        .data.w case_sub, $0000, $0000, $3FC0, $0000
        .data.w case_sub, $7F7F, $FFFF, $FF7F, $FFFF
        .data.w case_mul, $3FC0, $0000, $4020, $0000    ; 1.5 * 2.5
        .data.w case_mul, $3FC0, $0000, $C020, $0000
        .data.w case_mul, $BFC0, $0000, $C020, $0000
        .data.w case_mul, $4049, $0FDB, $402D, $F854
        .data.w case_mul, $4049, $0FDB, $4049, $0FDB    ; a square
        .data.w case_mul, $C049, $0FDB, $C049, $0FDB
        .data.w case_mul, $3F80, $00FF, $3F80, $FF01    ; the low bytes count
        .data.w case_mul, $4640, $E6B7, $C2F6, $E97A
        .data.w case_mul, $3FFF, $FE00, $3FFF, $FE00
        .data.w case_mul, $0000, $0000, $C020, $0000
        .data.w case_mul, $C020, $0000, $8000, $0000
        .data.w case_mul, $7F00, $0000, $3FFF, $FFFF    ; just in range
        .data.w case_mul, $7F00, $0000, $4000, $0000    ; overflow
        .data.w case_mul, $7F00, $0000, $C000, $0000
        .data.w case_mul, $0080, $0000, $3F80, $0000    ; just in range
        .data.w case_mul, $8080, $0000, $3F00, $0000    ; underflow
        .data.w case_div, $40F0, $0000, $4020, $0000    ; 7.5 / 2.5
        .data.w case_div, $3F80, $0000, $4040, $0000    ; 1 / 3
        .data.w case_div, $BF80, $0000, $4040, $0000
        .data.w case_div, $C040, $0000, $BF80, $0000
        .data.w case_div, $4049, $0FDB, $402D, $F854
        .data.w case_div, $402D, $F854, $4049, $0FDB
        .data.w case_div, $4640, $E6B7, $C2F6, $E979
        .data.w case_div, $4049, $0FDB, $4049, $0FDB
        .data.w case_div, $3F80, $0000, $3FFF, $FFFF
        .data.w case_div, $0000, $0000, $C040, $0000
        .data.w case_div, $3F80, $0000, $0000, $0000    ; by zero: the largest
        .data.w case_div, $BF80, $0000, $0000, $0000
        .data.w case_div, $0000, $0000, $0000, $0000
        .data.w case_div, $7F00, $0000, $3F00, $0000    ; overflow
        .data.w case_div, $7F00, $0000, $BF00, $0000
        .data.w case_div, $0080, $0000, $3F80, $0000    ; just in range
        .data.w case_div, $0080, $0000, $C000, $0000    ; underflow
        .data.w case_cmp, $3FC0, $0000, $4020, $0000
        .data.w case_cmp, $4020, $0000, $3FC0, $0000
        .data.w case_cmp, $4020, $0000, $4020, $0000
        .data.w case_cmp, $C020, $0000, $BFC0, $0000
        .data.w case_cmp, $BFC0, $0000, $C020, $0000
        .data.w case_cmp, $C020, $0000, $C020, $0000
        .data.w case_cmp, $BFC0, $0000, $3FC0, $0000
        .data.w case_cmp, $3FC0, $0000, $BFC0, $0000
        .data.w case_cmp, $0000, $0000, $8000, $0000    ; 0 = -0
        .data.w case_cmp, $0000, $0000, $BFC0, $0000
        .data.w case_cmp, $0000, $0000, $3FC0, $0000
        .data.w case_cmp, $3F80, $8000, $3F80, $7FFF    ; the low words decide
        .data.w case_cmp, $BF80, $8000, $BF80, $7FFF
        .data.w case_flti, $0000, $0000, 0, 0
        .data.w case_flti, $0000, $0001, 0, 0
        .data.w case_flti, $0000, $FFFF, 0, 0           ; -1
        .data.w case_flti, $0000, $012C, 0, 0           ; 300
        .data.w case_flti, $0000, $7FFF, 0, 0
        .data.w case_flti, $0000, $8000, 0, 0           ; -32768
        .data.w case_flti, $0000, $3039, 0, 0           ; 12345
        .data.w case_fltl, $0000, $0000, 0, 0
        .data.w case_fltl, $0000, $0001, 0, 0
        .data.w case_fltl, $FFFF, $FFFF, 0, 0
        .data.w case_fltl, $075B, $CD15, 0, 0           ; 123456789
        .data.w case_fltl, $F8A4, $32EB, 0, 0           ; -123456789
        .data.w case_fltl, $7FFF, $FFFF, 0, 0
        .data.w case_fltl, $8000, $0000, 0, 0
        .data.w case_fltl, $0001, $2345, 0, 0
        .data.w case_fltl, $FFFF, $0000, 0, 0
        .data.w case_fixi, $0000, $0000, 0, 0
        .data.w case_fixi, $3F7F, $FFFF, 0, 0           ; just below 1
        .data.w case_fixi, $4020, $0000, 0, 0           ; 2.5
        .data.w case_fixi, $C020, $0000, 0, 0
        .data.w case_fixi, $46FF, $FFFF, 0, 0           ; just below 32768
        .data.w case_fixi, $4700, $0000, 0, 0
        .data.w case_fixi, $4640, $E6B7, 0, 0           ; 12345.678
        .data.w case_fixi, $C700, $0000, 0, 0           ; -32768
        .data.w case_fixi, $C780, $0000, 0, 0
        .data.w case_fixl, $3F7F, $FFFF, 0, 0
        .data.w case_fixl, $4020, $0000, 0, 0
        .data.w case_fixl, $C020, $0000, 0, 0
        .data.w case_fixl, $4CEB, $79A3, 0, 0           ; 123456792
        .data.w case_fixl, $CCEB, $79A3, 0, 0
        .data.w case_fixl, $4780, $00FF, 0, 0           ; 65537.99
        .data.w case_fixl, $C640, $E6B7, 0, 0
        .data.w case_fixl, $4EFF, $FFFF, 0, 0
        .data.w case_fixl, $4F00, $0000, 0, 0           ; 2^31
        .data.w case_fixl, $CF00, $0000, 0, 0
        .data.w case_fixl, $CF80, $0000, 0, 0
        .data.w 0
