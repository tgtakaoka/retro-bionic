;;; -*- mode: asm; mode: flyspell-prog; -*-
;;; Call every entry of our own fast floating point, ffp.asm, on the
;;; cases of ../arith/arith_ffp.py, and print the results as the hex of
;;; their bits, which must match ../arith/arith_ffp.golden.

;;; Print every case
;;; @clobber A X Y
arith_ffp:
        lda     #cases & $FF
        sta     vCase
        lda     #cases >> 8
        sta     vCase+1
arith_ffp_loop:
        ldy     #0
        lda     (vCase),Y
        sta     vPtr
        iny
        lda     (vCase),Y
        beq     arith_ffp_exit
        sta     vPtr+1
        jsr     arith_ffp_case
        jsr     newline
        clc
        lda     vCase
        adc     #CASE_SIZE
        sta     vCase
        bcc     arith_ffp_loop
        inc     vCase+1
        bne     arith_ffp_loop  ; always branch
arith_ffp_exit:
        rts
arith_ffp_case:
        jmp     (vPtr)

;;; A case, which vCase points to: its routine below, and A and B
CASE_A          =       2
CASE_B          =       6
CASE_SIZE       =       10

case_add:
        lda     #'+'
        jsr     print_load
        jsr     ffpAdd
        jmp     print_result
case_sub:
        lda     #'-'
        jsr     print_load
        jsr     ffpSub
        jmp     print_result
case_mul:
        lda     #'*'
        jsr     print_load
        jsr     ffpMul
        jmp     print_result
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
        bpl     case_cmp_gt
        lda     #'<'
        bne     print_expr      ; always branch
case_cmp_gt:
        lda     #'>'
        bne     print_expr      ; always branch
case_cmp_eq:
        lda     #'='

;;; Print "A op B"
;;; @param A op
;;; @clobber A X Y
print_expr:
        pha
        jsr     print_a
        jsr     putspace
        pla
        jsr     putchar
        jsr     putspace
        ldx     #vB
        jmp     put_hex32

case_flti:                      ; "float word = result"
        lda     #str_float-strings
        jsr     puts
        jsr     load_ab
        ldx     #FPA
        jsr     put_hex16
        lda     FPA
        ldx     FPA+1
        jsr     ffpFlti
        jmp     print_result
case_fltl:                      ; "float long = result"
        lda     #str_float-strings
        jsr     puts
        jsr     print_a
        jsr     ffpFltl
        jmp     print_result
case_fixi:                      ; "int A = word"
        lda     #str_int-strings
        jsr     puts
        jsr     print_a
        jsr     ffpFixi
        sta     vR
        stx     vR+1
        jsr     print_equal
        ldx     #vR
        jmp     put_hex16
case_fixl:                      ; "long A = long"
        lda     #str_long-strings
        jsr     puts
        jsr     print_a
        jsr     ffpFixl
        jmp     print_result

;;; Print "A op B", and load the operands
;;; @param A op
;;; @return FPA A
;;; @return X #vB, the address of B
;;; @clobber A Y
print_load:
        jsr     print_expr
;;; Load the operands
;;; @return FPA A
;;; @return X #vB, the address of B
;;; @clobber A Y
load_ab:
        ldy     #CASE_B+3
        ldx     #3
load_b:
        lda     (vCase),Y
        sta     vB,X
        dey
        dex
        bpl     load_b
        ldx     #3
load_a:
        lda     (vCase),Y
        sta     FPA,X
        dey
        dex
        bpl     load_a
        ldx     #vB
        rts

;;; Print " = "
;;; @clobber A
print_equal:
        jsr     putspace
        lda     #'='
        jsr     putchar
        jmp     putspace

;;; Print a NUL-terminated string
;;; @param A offset of the string in strings
;;; @clobber A X
puts:
        tax
puts_loop:
        lda     strings,X
        beq     puts_end
        jsr     putchar
        inx
        bne     puts_loop       ; always branch
puts_end:
        rts

;;; Load the operands, and print A in hex
;;; @return FPA A
;;; @clobber A X Y
print_a:
        jsr     load_ab
        ldx     #FPA
;;; Print the long at X in the zero page in hex
;;; @clobber A Y
put_hex32:
        lda     3,X
        jsr     put_hex8
        lda     2,X
        jsr     put_hex8
;;; Print the word at X in the zero page in hex
;;; @clobber A Y
put_hex16:
        lda     1,X
        jsr     put_hex8
        lda     0,X
;;; Print A in hex
;;; @clobber A Y
put_hex8:
        tay
        lsr     A
        lsr     A
        lsr     A
        lsr     A
        jsr     put_hex4
        tya
        and     #$0F
put_hex4:
        ora     #'0'
        cmp     #'9'+1
        bcc     putchar
        adc     #'A'-'9'-1-1    ; C=1
        bne     putchar         ; always branch

;;; Print out char
;;; @param A char
;;; @clobber A
putspace:
        lda     #' '
        bne     putchar         ; always branch
newline:
        lda     #$0D
        jsr     putchar
        lda     #$0A
putchar:
        pha
putchar_loop:
        lda     ACIA_status
        and     #TDRE_bm
        beq     putchar_loop
        pla
        sta     ACIA_data
        rts

strings:
str_float:
        .byte   "float ", 0
str_int:
        .byte   "int ", 0
str_long:
        .byte   "long ", 0

cases:
        .word case_add, $0000, $3FC0, $0000, $4010              ; 1.5 + 2.25
        .word case_add, $0000, $3FC0, $0000, $C010              ; 1.5 + -2.25
        .word case_add, $0000, $BFC0, $0000, $C010
        .word case_add, $0000, $4010, $0000, $BFC0
        .word case_add, $0000, $3FC0, $0000, $BFC0              ; equal and opposite: +0
        .word case_add, $0000, $0000, $0000, $C010
        .word case_add, $0000, $C010, $0000, $0000
        .word case_add, $0000, $8000, $0000, $8000              ; -0 + -0: +0
        .word case_add, $FFFF, $3FFF, $0001, $3F80              ; a carry out
        .word case_add, $0000, $3F80, $8081, $3B80              ; aligned by 8 bits
        .word case_add, $0000, $3F80, $8081, $3780              ; by 16
        .word case_add, $0000, $3F80, $0000, $3380              ; by 24: too small to count
        .word case_add, $0000, $3F80, $FFFF, $3C7F              ; by 7
        .word case_add, $E6B7, $4640, $E979, $42F6              ; 12345.678 + 123.456
        .word case_add, $E6B7, $4640, $E979, $C2F6
        .word case_add, $0001, $3F80, $0000, $BF80              ; all but the last bit cancel
        .word case_add, $FFFF, $7F7F, $FFFF, $7F7F              ; overflow
        .word case_add, $FFFF, $FF7F, $0000, $FF00
        .word case_add, $0001, $0080, $0000, $8080              ; underflow
        .word case_sub, $0000, $3FC0, $0000, $4010
        .word case_sub, $0000, $4010, $0000, $3FC0
        .word case_sub, $0000, $BFC0, $0000, $4010
        .word case_sub, $0FDB, $4049, $F854, $402D              ; pi - e
        .word case_sub, $0000, $3F80, $0000, $3400              ; aligned by 23
        .word case_sub, $0000, $3F80, $FF00, $3BFF
        .word case_sub, $8000, $3F80, $0001, $3F80              ; 7 bits cancel
        .word case_sub, $0FDB, $4049, $0FDB, $4049
        .word case_sub, $0000, $0000, $0000, $3FC0
        .word case_sub, $FFFF, $7F7F, $FFFF, $FF7F
        .word case_mul, $0000, $3FC0, $0000, $4020              ; 1.5 * 2.5
        .word case_mul, $0000, $3FC0, $0000, $C020
        .word case_mul, $0000, $BFC0, $0000, $C020
        .word case_mul, $0FDB, $4049, $F854, $402D
        .word case_mul, $0FDB, $4049, $0FDB, $4049              ; a square
        .word case_mul, $0FDB, $C049, $0FDB, $C049
        .word case_mul, $00FF, $3F80, $FF01, $3F80              ; the low bytes count
        .word case_mul, $E6B7, $4640, $E97A, $C2F6
        .word case_mul, $FE00, $3FFF, $FE00, $3FFF
        .word case_mul, $0000, $0000, $0000, $C020
        .word case_mul, $0000, $C020, $0000, $8000
        .word case_mul, $0000, $7F00, $FFFF, $3FFF              ; just in range
        .word case_mul, $0000, $7F00, $0000, $4000              ; overflow
        .word case_mul, $0000, $7F00, $0000, $C000
        .word case_mul, $0000, $0080, $0000, $3F80              ; just in range
        .word case_mul, $0000, $8080, $0000, $3F00              ; underflow
        .word case_div, $0000, $40F0, $0000, $4020              ; 7.5 / 2.5
        .word case_div, $0000, $3F80, $0000, $4040              ; 1 / 3
        .word case_div, $0000, $BF80, $0000, $4040
        .word case_div, $0000, $C040, $0000, $BF80
        .word case_div, $0FDB, $4049, $F854, $402D
        .word case_div, $F854, $402D, $0FDB, $4049
        .word case_div, $E6B7, $4640, $E979, $C2F6
        .word case_div, $0FDB, $4049, $0FDB, $4049
        .word case_div, $0000, $3F80, $FFFF, $3FFF
        .word case_div, $0000, $0000, $0000, $C040
        .word case_div, $0000, $3F80, $0000, $0000              ; by zero: the largest
        .word case_div, $0000, $BF80, $0000, $0000
        .word case_div, $0000, $0000, $0000, $0000
        .word case_div, $0000, $7F00, $0000, $3F00              ; overflow
        .word case_div, $0000, $7F00, $0000, $BF00
        .word case_div, $0000, $0080, $0000, $3F80              ; just in range
        .word case_div, $0000, $0080, $0000, $C000              ; underflow
        .word case_cmp, $0000, $3FC0, $0000, $4020
        .word case_cmp, $0000, $4020, $0000, $3FC0
        .word case_cmp, $0000, $4020, $0000, $4020
        .word case_cmp, $0000, $C020, $0000, $BFC0
        .word case_cmp, $0000, $BFC0, $0000, $C020
        .word case_cmp, $0000, $C020, $0000, $C020
        .word case_cmp, $0000, $BFC0, $0000, $3FC0
        .word case_cmp, $0000, $3FC0, $0000, $BFC0
        .word case_cmp, $0000, $0000, $0000, $8000              ; 0 = -0
        .word case_cmp, $0000, $0000, $0000, $BFC0
        .word case_cmp, $0000, $0000, $0000, $3FC0
        .word case_cmp, $8000, $3F80, $7FFF, $3F80              ; the low words decide
        .word case_cmp, $8000, $BF80, $7FFF, $BF80
        .word case_flti, $0000, $0000, 0, 0
        .word case_flti, $0001, $0000, 0, 0
        .word case_flti, $FFFF, $0000, 0, 0                     ; -1
        .word case_flti, $012C, $0000, 0, 0                     ; 300
        .word case_flti, $7FFF, $0000, 0, 0
        .word case_flti, $8000, $0000, 0, 0                     ; -32768
        .word case_flti, $3039, $0000, 0, 0                     ; 12345
        .word case_fltl, $0000, $0000, 0, 0
        .word case_fltl, $0001, $0000, 0, 0
        .word case_fltl, $FFFF, $FFFF, 0, 0
        .word case_fltl, $CD15, $075B, 0, 0                     ; 123456789
        .word case_fltl, $32EB, $F8A4, 0, 0                     ; -123456789
        .word case_fltl, $FFFF, $7FFF, 0, 0
        .word case_fltl, $0000, $8000, 0, 0
        .word case_fltl, $2345, $0001, 0, 0
        .word case_fltl, $0000, $FFFF, 0, 0
        .word case_fixi, $0000, $0000, 0, 0
        .word case_fixi, $FFFF, $3F7F, 0, 0                     ; just below 1
        .word case_fixi, $0000, $4020, 0, 0                     ; 2.5
        .word case_fixi, $0000, $C020, 0, 0
        .word case_fixi, $FFFF, $46FF, 0, 0                     ; just below 32768
        .word case_fixi, $0000, $4700, 0, 0
        .word case_fixi, $E6B7, $4640, 0, 0                     ; 12345.678
        .word case_fixi, $0000, $C700, 0, 0                     ; -32768
        .word case_fixi, $0000, $C780, 0, 0
        .word case_fixl, $FFFF, $3F7F, 0, 0
        .word case_fixl, $0000, $4020, 0, 0
        .word case_fixl, $0000, $C020, 0, 0
        .word case_fixl, $79A3, $4CEB, 0, 0                     ; 123456792
        .word case_fixl, $79A3, $CCEB, 0, 0
        .word case_fixl, $00FF, $4780, 0, 0                     ; 65537.99
        .word case_fixl, $E6B7, $C640, 0, 0
        .word case_fixl, $FFFF, $4EFF, 0, 0
        .word case_fixl, $0000, $4F00, 0, 0                     ; 2^31
        .word case_fixl, $0000, $CF00, 0, 0
        .word case_fixl, $0000, $CF80, 0, 0
        .word 0
