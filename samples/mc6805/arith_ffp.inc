;;; -*- mode: asm; mode: flyspell-prog; -*-
;;; Call every entry of our own fast floating point, ffp.asm, on the
;;; cases of ../arith/arith_ffp.py, and print the results as the hex of
;;; their bits, which must match ../arith/arith_ffp.golden.
;;; In MC6805 code, for the MC68HC05 and the MC68HC08 too. It is in RAM,
;;; and changes the addresses in two of its instructions.

;;; Print every case
;;; @clobber A X
arith_ffp:
        lda     #cases>>8
        sta     arith_ffp_fetch+1
        lda     #cases&255
        sta     arith_ffp_fetch+2
arith_ffp_loop:
        ldx     #CASE_SIZE-1
arith_ffp_fetch:
        lda     cases,x
        sta     vCase,x
        decx
        bpl     arith_ffp_fetch
        lda     vCase
        sta     arith_ffp_call+1
        ora     vCase+1
        beq     arith_ffp_exit
        lda     vCase+1
        sta     arith_ffp_call+2
arith_ffp_call:
        jsr     case_add
        jsr     newline
        lda     arith_ffp_fetch+2
        add     #CASE_SIZE
        sta     arith_ffp_fetch+2
        lda     arith_ffp_fetch+1
        adc     #0
        sta     arith_ffp_fetch+1
        bra     arith_ffp_loop
arith_ffp_exit:
        rts

;;; A case: its routine below, and A and B
CASE_SIZE:      equ     10

case_add:
        lda     #'+'
        jsr     print_load
        jsr     ffpAdd
        bra     print_result
case_sub:
        lda     #'-'
        jsr     print_load
        jsr     ffpSub
        bra     print_result
case_mul:
        lda     #'*'
        jsr     print_load
        jsr     ffpMul
        bra     print_result
case_div:
        lda     #'/'
        jsr     print_load
        jsr     ffpDiv
print_result:                   ; " = FPA"
        jsr     print_equal
        ldx     #FPA
        jmp     put_hex32

case_cmp:                       ; "A rel B"
        jsr     load_ab
        jsr     ffpCmp
        beq     case_cmp_eq
        bhi     case_cmp_gt
        lda     #'<'
        bra     print_expr
case_cmp_gt:
        lda     #'>'
        bra     print_expr
case_cmp_eq:
        lda     #'='

;;; Print "A op B"
;;; @param A op
;;; @clobber A X
print_expr:
        sta     print_expr_op
        jsr     print_a
        jsr     putspace
        lda     print_expr_op
        jsr     putchar
        jsr     putspace
        ldx     #vB
        jmp     put_hex32
print_expr_op:
        rmb     1

case_flti:                      ; "float word = result"
        ldx     #str_float-strings
        jsr     puts
        ldx     #vA+2
        jsr     put_hex16
        ldx     vA+2
        lda     vA+3
        jsr     ffpFlti
        bra     print_result
case_fltl:                      ; "float long = result"
        ldx     #str_float-strings
        jsr     puts
        jsr     print_a
        ldx     #vA
        jsr     ffpFltl
        bra     print_result
case_fixi:                      ; "int A = word"
        ldx     #str_int-strings
        jsr     puts
        jsr     print_a
        ldx     #vA
        jsr     ffpFixi
        stx     vR
        sta     vR+1
        bsr     print_equal
        ldx     #vR
        bra     put_hex16
case_fixl:                      ; "long A = long"
        ldx     #str_long-strings
        jsr     puts
        jsr     print_a
        ldx     #vA
        jsr     ffpFixl
        bra     print_result

;;; Print "A op B", and point to the operands
;;; @param A op
;;; @return A the address of A
;;; @return X the address of B
print_load:
        bsr     print_expr
load_ab:
        lda     #vA
        ldx     #vB
        rts

;;; Print " = "
;;; @clobber A
print_equal:
        bsr     putspace
        lda     #'='
        bsr     putchar
        bra     putspace

;;; Print a NUL-terminated string
;;; @param X string, as an offset from strings
;;; @clobber A X
puts:
        lda     strings,x
        beq     puts_end
        bsr     putchar
        incx
        bra     puts
puts_end:
        rts

;;; Print A in hex
;;; @clobber A X
print_a:
        ldx     #vA
;;; Print the 4 bytes at X in hex
;;; @return X the address after them
;;; @clobber A
put_hex32:
        bsr     put_hex16
;;; Print the 2 bytes at X in hex
;;; @return X the address after them
;;; @clobber A
put_hex16:
        bsr     put_hex8
put_hex8:
        lda     ,x
        lsra
        lsra
        lsra
        lsra
        bsr     put_hex4
        lda     ,x
        incx
        and     #$0F
put_hex4:
        add     #'0'
        cmp     #'9'
        bls     putchar
        add     #'A'-'9'-1
        bra     putchar

;;; Print a space, CR LF (newline) or char A (putchar)
;;; @param A char for putchar
;;; @clobber A
putspace:
        lda     #' '
        bra     putchar
newline:
        lda     #$0D
        bsr     putchar
        lda     #$0A
putchar:
        sta     putchar_a
putchar_loop:
        lda     COP_RESET       ; service the MC68HC08's COP
        sta     COP_RESET
        lda     ACIA_status
        bit     #TDRE_bm
        beq     putchar_loop
        lda     putchar_a
        sta     ACIA_data
        rts
putchar_a:
        rmb     1

strings:
str_float:      fcc     "float "
                fcb     0
str_int:        fcc     "int "
                fcb     0
str_long:       fcc     "long "
                fcb     0

cases:
        fdb     case_add, $3FC0, $0000, $4010, $0000    ; 1.5 + 2.25
        fdb     case_add, $3FC0, $0000, $C010, $0000    ; 1.5 + -2.25
        fdb     case_add, $BFC0, $0000, $C010, $0000
        fdb     case_add, $4010, $0000, $BFC0, $0000
        fdb     case_add, $3FC0, $0000, $BFC0, $0000    ; equal and opposite: +0
        fdb     case_add, $0000, $0000, $C010, $0000
        fdb     case_add, $C010, $0000, $0000, $0000
        fdb     case_add, $8000, $0000, $8000, $0000    ; -0 + -0: +0
        fdb     case_add, $3FFF, $FFFF, $3F80, $0001    ; a carry out
        fdb     case_add, $3F80, $0000, $3B80, $8081    ; aligned by 8 bits
        fdb     case_add, $3F80, $0000, $3780, $8081    ; by 16
        fdb     case_add, $3F80, $0000, $3380, $0000    ; by 24: too small to count
        fdb     case_add, $3F80, $0000, $3C7F, $FFFF    ; by 7
        fdb     case_add, $4640, $E6B7, $42F6, $E979    ; 12345.678 + 123.456
        fdb     case_add, $4640, $E6B7, $C2F6, $E979
        fdb     case_add, $3F80, $0001, $BF80, $0000    ; all but the last bit cancel
        fdb     case_add, $7F7F, $FFFF, $7F7F, $FFFF    ; overflow
        fdb     case_add, $FF7F, $FFFF, $FF00, $0000
        fdb     case_add, $0080, $0001, $8080, $0000    ; underflow
        fdb     case_sub, $3FC0, $0000, $4010, $0000
        fdb     case_sub, $4010, $0000, $3FC0, $0000
        fdb     case_sub, $BFC0, $0000, $4010, $0000
        fdb     case_sub, $4049, $0FDB, $402D, $F854    ; pi - e
        fdb     case_sub, $3F80, $0000, $3400, $0000    ; aligned by 23
        fdb     case_sub, $3F80, $0000, $3BFF, $FF00
        fdb     case_sub, $3F80, $8000, $3F80, $0001    ; 7 bits cancel
        fdb     case_sub, $4049, $0FDB, $4049, $0FDB
        fdb     case_sub, $0000, $0000, $3FC0, $0000
        fdb     case_sub, $7F7F, $FFFF, $FF7F, $FFFF
        fdb     case_mul, $3FC0, $0000, $4020, $0000    ; 1.5 * 2.5
        fdb     case_mul, $3FC0, $0000, $C020, $0000
        fdb     case_mul, $BFC0, $0000, $C020, $0000
        fdb     case_mul, $4049, $0FDB, $402D, $F854
        fdb     case_mul, $4049, $0FDB, $4049, $0FDB    ; a square
        fdb     case_mul, $C049, $0FDB, $C049, $0FDB
        fdb     case_mul, $3F80, $00FF, $3F80, $FF01    ; the low bytes count
        fdb     case_mul, $4640, $E6B7, $C2F6, $E97A
        fdb     case_mul, $3FFF, $FE00, $3FFF, $FE00
        fdb     case_mul, $0000, $0000, $C020, $0000
        fdb     case_mul, $C020, $0000, $8000, $0000
        fdb     case_mul, $7F00, $0000, $3FFF, $FFFF    ; just in range
        fdb     case_mul, $7F00, $0000, $4000, $0000    ; overflow
        fdb     case_mul, $7F00, $0000, $C000, $0000
        fdb     case_mul, $0080, $0000, $3F80, $0000    ; just in range
        fdb     case_mul, $8080, $0000, $3F00, $0000    ; underflow
        fdb     case_div, $40F0, $0000, $4020, $0000    ; 7.5 / 2.5
        fdb     case_div, $3F80, $0000, $4040, $0000    ; 1 / 3
        fdb     case_div, $BF80, $0000, $4040, $0000
        fdb     case_div, $C040, $0000, $BF80, $0000
        fdb     case_div, $4049, $0FDB, $402D, $F854
        fdb     case_div, $402D, $F854, $4049, $0FDB
        fdb     case_div, $4640, $E6B7, $C2F6, $E979
        fdb     case_div, $4049, $0FDB, $4049, $0FDB
        fdb     case_div, $3F80, $0000, $3FFF, $FFFF
        fdb     case_div, $0000, $0000, $C040, $0000
        fdb     case_div, $3F80, $0000, $0000, $0000    ; by zero: the largest
        fdb     case_div, $BF80, $0000, $0000, $0000
        fdb     case_div, $0000, $0000, $0000, $0000
        fdb     case_div, $7F00, $0000, $3F00, $0000    ; overflow
        fdb     case_div, $7F00, $0000, $BF00, $0000
        fdb     case_div, $0080, $0000, $3F80, $0000    ; just in range
        fdb     case_div, $0080, $0000, $C000, $0000    ; underflow
        fdb     case_cmp, $3FC0, $0000, $4020, $0000
        fdb     case_cmp, $4020, $0000, $3FC0, $0000
        fdb     case_cmp, $4020, $0000, $4020, $0000
        fdb     case_cmp, $C020, $0000, $BFC0, $0000
        fdb     case_cmp, $BFC0, $0000, $C020, $0000
        fdb     case_cmp, $C020, $0000, $C020, $0000
        fdb     case_cmp, $BFC0, $0000, $3FC0, $0000
        fdb     case_cmp, $3FC0, $0000, $BFC0, $0000
        fdb     case_cmp, $0000, $0000, $8000, $0000    ; 0 = -0
        fdb     case_cmp, $0000, $0000, $BFC0, $0000
        fdb     case_cmp, $0000, $0000, $3FC0, $0000
        fdb     case_cmp, $3F80, $8000, $3F80, $7FFF    ; the low words decide
        fdb     case_cmp, $BF80, $8000, $BF80, $7FFF
        fdb     case_flti, $0000, $0000, 0, 0
        fdb     case_flti, $0000, $0001, 0, 0
        fdb     case_flti, $0000, $FFFF, 0, 0           ; -1
        fdb     case_flti, $0000, $012C, 0, 0           ; 300
        fdb     case_flti, $0000, $7FFF, 0, 0
        fdb     case_flti, $0000, $8000, 0, 0           ; -32768
        fdb     case_flti, $0000, $3039, 0, 0           ; 12345
        fdb     case_fltl, $0000, $0000, 0, 0
        fdb     case_fltl, $0000, $0001, 0, 0
        fdb     case_fltl, $FFFF, $FFFF, 0, 0
        fdb     case_fltl, $075B, $CD15, 0, 0           ; 123456789
        fdb     case_fltl, $F8A4, $32EB, 0, 0           ; -123456789
        fdb     case_fltl, $7FFF, $FFFF, 0, 0
        fdb     case_fltl, $8000, $0000, 0, 0
        fdb     case_fltl, $0001, $2345, 0, 0
        fdb     case_fltl, $FFFF, $0000, 0, 0
        fdb     case_fixi, $0000, $0000, 0, 0
        fdb     case_fixi, $3F7F, $FFFF, 0, 0           ; just below 1
        fdb     case_fixi, $4020, $0000, 0, 0           ; 2.5
        fdb     case_fixi, $C020, $0000, 0, 0
        fdb     case_fixi, $46FF, $FFFF, 0, 0           ; just below 32768
        fdb     case_fixi, $4700, $0000, 0, 0
        fdb     case_fixi, $4640, $E6B7, 0, 0           ; 12345.678
        fdb     case_fixi, $C700, $0000, 0, 0           ; -32768
        fdb     case_fixi, $C780, $0000, 0, 0
        fdb     case_fixl, $3F7F, $FFFF, 0, 0
        fdb     case_fixl, $4020, $0000, 0, 0
        fdb     case_fixl, $C020, $0000, 0, 0
        fdb     case_fixl, $4CEB, $79A3, 0, 0           ; 123456792
        fdb     case_fixl, $CCEB, $79A3, 0, 0
        fdb     case_fixl, $4780, $00FF, 0, 0           ; 65537.99
        fdb     case_fixl, $C640, $E6B7, 0, 0
        fdb     case_fixl, $4EFF, $FFFF, 0, 0
        fdb     case_fixl, $4F00, $0000, 0, 0           ; 2^31
        fdb     case_fixl, $CF00, $0000, 0, 0
        fdb     case_fixl, $CF80, $0000, 0, 0
        fdb     0
