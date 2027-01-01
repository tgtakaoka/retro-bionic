;;; -*- mode: asm; mode: flyspell-prog; -*-
;;; Call every entry of our own fast floating point, ffp.asm, on the
;;; cases of ../arith/arith_ffp.py, and print the results as the hex of
;;; their bits, which must match ../arith/arith_ffp.golden.
;;; In MC6800 code, for the MC6801 and the MC68HC11 too.

;;; Print every case
;;; @clobber A B X
arith_ffp:
        ldx     #cases
arith_ffp_loop:
        stx     vCase
        ldx     0,X
        beq     arith_ffp_exit
        jsr     0,X
        jsr     newline
        ldab    #CASE_SIZE
        ldx     vCase
arith_ffp_next:
        inx
        decb
        bne     arith_ffp_next
        bra     arith_ffp_loop
arith_ffp_exit:
        rts

;;; A case, which vCase points to: its routine below, and A and B
CASE_A:         equ     2
CASE_B:         equ     6
CASE_SIZE:      equ     10

case_add:
        ldaa    #'+'
        jsr     print_load
        jsr     ffpAdd
        bra     print_result
case_sub:
        ldaa    #'-'
        jsr     print_load
        jsr     ffpSub
        bra     print_result
case_mul:
        ldaa    #'*'
        jsr     print_load
        jsr     ffpMul
        bra     print_result
case_div:
        ldaa    #'/'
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
        bgt     case_cmp_gt
        ldaa    #'<'
        bra     print_expr
case_cmp_gt:
        ldaa    #'>'
        bra     print_expr
case_cmp_eq:
        ldaa    #'='

;;; Print "A op B"
;;; @param A op
;;; @clobber A B X
print_expr:
        psha
        jsr     print_a
        jsr     putspace
        pula
        jsr     putchar
        jsr     putspace
        jmp     put_hex32       ; X=B, next to A

case_flti:                      ; "float word = result"
        ldx     #str_float
        jsr     puts
        ldx     vCase
        inx
        inx
        inx
        inx
        jsr     put_hex16
        ldx     vCase
        ldaa    CASE_A+2,X
        ldab    CASE_A+3,X
        jsr     ffpFlti
        bra     print_result
case_fltl:                      ; "float long = result"
        ldx     #str_float
        jsr     puts
        jsr     print_a
        ldx     vCase
        ldaa    CASE_A,X
        ldab    CASE_A+1,X
        ldx     CASE_A+2,X
        jsr     ffpFltl
        jmp     print_result
case_fixi:                      ; "int A = word"
        ldx     #str_int
        jsr     puts
        jsr     print_a
        jsr     load_ab
        jsr     ffpFixi
        staa    vR
        stab    vR+1
        jsr     print_equal
        ldx     #vR
        jmp     put_hex16
case_fixl:                      ; "long A = long"
        ldx     #str_long
        jsr     puts
        jsr     print_a
        jsr     load_ab
        jsr     ffpFixl
        staa    FPA
        stab    FPA+1
        stx     FPA+2
        jmp     print_result

;;; Print "A op B", and load the operands
;;; @param A op
;;; @return FPA A
;;; @return X the address of B, in the direct page
;;; @clobber A B
print_load:
        bsr     print_expr
;;; Load the operands
;;; @return FPA A
;;; @return X the address of B, in the direct page
load_ab:
        ldx     vCase
        ldx     CASE_A,X
        stx     FPA
        ldx     vCase
        ldx     CASE_A+2,X
        stx     FPA+2
        ldx     vCase
        ldx     CASE_B,X
        stx     vB
        ldx     vCase
        ldx     CASE_B+2,X
        stx     vB+2
        ldx     #vB
        rts

;;; Print " = "
;;; @clobber A
print_equal:
        bsr     putspace
        ldaa    #'='
        bsr     putchar
        bra     putspace

;;; Print a NUL-terminated string
;;; @param X string
;;; @clobber A X
puts:
        ldaa    0,X
        beq     puts_end
        bsr     putchar
        inx
        bra     puts
puts_end:
        rts

;;; Print A in hex
;;; @return X the address of the case's B
;;; @clobber A B
print_a:
        ldx     vCase
        inx
        inx
;;; Print the 4 bytes at X in hex
;;; @return X the address after them
;;; @clobber A B
put_hex32:
        bsr     put_hex16
;;; Print the 2 bytes at X in hex
;;; @return X the address after them
;;; @clobber A B
put_hex16:
        bsr     put_hex8
put_hex8:
        ldab    0,X
        inx
        tba
        lsra
        lsra
        lsra
        lsra
        bsr     put_hex4
        tba
        anda    #$0F
put_hex4:
        adda    #'0'
        cmpa    #'9'
        bls     putchar
        adda    #'A'-'9'-1
        bra     putchar

;;; Print out char
;;; @param A char
;;; @clobber A
putspace:
        ldaa    #' '
        bra     putchar
newline:
        ldaa    #$0D
        bsr     putchar
        ldaa    #$0A
putchar:
        pshb
        ldab    ACIA_status
        bitb    #TDRE_bm
        pulb
        beq     putchar
        staa    ACIA_data
        rts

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
