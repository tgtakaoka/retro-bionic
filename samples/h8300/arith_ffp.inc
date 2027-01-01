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
        push    r6              ; the library may change R2-R6
        jsr     @r0
        jsr     @newline
        pop     r6
        mov.w   #CASE_SIZE, r0
        add.w   r0, r6
        bra     arith_ffp_loop
arith_ffp_exit:
        rts

;;; A case, which R6 points to: its routine below, and A and B, the high
;;; word first
CASE_A:         equ     2
CASE_B:         equ     6
CASE_SIZE:      equ     10

case_add:
        mov.b   #"+", r0l
        mov.w   #FADD, r4
        bra     case_binary
case_sub:
        mov.b   #"-", r0l
        mov.w   #FSUB, r4
        bra     case_binary
case_mul:
        mov.b   #"*", r0l
        mov.w   #FMUL, r4
        bra     case_binary
case_div:
        mov.b   #"/", r0l
        mov.w   #FDIV, r4
case_binary:                    ; "A op B = result"
        jsr     @print_expr
        jsr     @load_ab
        jsr     @r4
print_result:
        jsr     @print_equal
        jmp     @put_hex32

case_cmp:                       ; "A rel B"
        jsr     @load_ab
        jsr     @FCMP
        blt     case_cmp_lt
        beq     case_cmp_eq
        mov.b   #">", r0l
        bra     print_expr
case_cmp_lt:
        mov.b   #"<", r0l
        bra     print_expr
case_cmp_eq:
        mov.b   #"=", r0l

;;; Print "A op B"
;;; @param R0L op
;;; @clobber R0-R3
print_expr:
        push    r0
        jsr     @load_ab
        jsr     @put_hex32
        jsr     @putspace
        pop     r0
        jsr     @putchar
        jsr     @putspace
        mov.w   @(CASE_B, r6), r0
        mov.w   @(CASE_B+2, r6), r1
        jmp     @put_hex32

case_flti:                      ; "float word = result"
        mov.w   #str_float, r2
        jsr     @puts
        mov.w   @(CASE_A+2, r6), r0
        jsr     @put_hex16
        mov.w   @(CASE_A+2, r6), r1
        jsr     @FLTI
        jmp     @print_result
case_fltl:                      ; "float long = result"
        mov.w   #str_float, r2
        jsr     @print_str_a
        jsr     @FLTL
        jmp     @print_result
case_fixi:                      ; "int A = word"
        mov.w   #str_int, r2
        jsr     @print_str_a
        jsr     @FIXI
        jsr     @print_equal
        mov.w   r1, r0
        jmp     @put_hex16
case_fixl:                      ; "long A = long"
        mov.w   #str_long, r2
        jsr     @print_str_a
        jsr     @FIXL
        jmp     @print_result

;;; Print a string and A, and load the operands
;;; @param R2 string
;;; @return R0:R1 A
;;; @return R2:R3 B
print_str_a:
        jsr     @puts
        jsr     @load_ab
        jsr     @put_hex32

;;; Load the operands
;;; @return R0:R1 A
;;; @return R2:R3 B
load_ab:
        mov.w   @(CASE_A, r6), r0
        mov.w   @(CASE_A+2, r6), r1
        mov.w   @(CASE_B, r6), r2
        mov.w   @(CASE_B+2, r6), r3
        rts

;;; Print " = "
print_equal:
        push    r0
        jsr     @putspace
        mov.b   #"=", r0l
        jsr     @putchar
        jsr     @putspace
        pop     r0
        rts

;;; Print a NUL-terminated string
;;; @param R2 string
;;; @clobber R0 R2
puts:
        mov.b   @r2+, r0l
        beq     puts_end
        jsr     @putchar
        bra     puts
puts_end:
        rts

;;; Print uint32_t in hex
;;; @param R0:R1 value
;;; @clobber R0
put_hex32:
        jsr     @put_hex16
        mov.w   r1, r0
;;; Print uint16_t in hex
;;; @param R0 value
;;; @clobber R0
put_hex16:
        push    r0
        mov.b   r0h, r0l
        jsr     @put_hex8
        pop     r0
put_hex8:
        push    r0
        shlr.b  r0l
        shlr.b  r0l
        shlr.b  r0l
        shlr.b  r0l
        jsr     @put_hex4
        pop     r0
put_hex4:
        and.b   #$0F, r0l
        cmp.b   #10, r0l
        blo     put_hex4_dec
        add.b   #"A"-10-"0", r0l
put_hex4_dec:
        add.b   #"0", r0l
        jmp     @putchar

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

;;; Local Variables:
;;; mode: asm
;;; End:
;;; vim: set ft=asm et ts=4 sw=4:
