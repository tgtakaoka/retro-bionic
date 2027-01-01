;;; -*- mode: asm; mode: flyspell-prog; -*-
;;; Call every entry of our own fast floating point, ffp.asm, on the
;;; cases of ../arith/arith_ffp.py, and print the results as the hex of
;;; their bits, which must match ../arith/arith_ffp.golden.
;;; In Z80 code, for the Z180, Z280 and Z380 too; the program has putchar,
;;; putspace and newline, which keep every register.

        align   2
;;; Print every case; the library keeps IY
;;; @clobber AF BC DE HL IX IY
arith_ffp:
        ld      IY, cases
arith_ffp_loop:
        ld      L, (IY+0)
        ld      H, (IY+1)
        ld      A, H
        or      L
        ret     Z
        call    call_hl
        call    newline
        ld      BC, CASE_SIZE
        add     IY, BC
        jr      arith_ffp_loop
        align   2
call_hl:
        jp      (HL)

;;; A case, which IY points to: its routine below, and A and B, the low
;;; word first
CASE_A:         equ     2
CASE_B:         equ     6
CASE_SIZE:      equ     10

        align   2
case_add:
        ld      A, '+'
        call    print_load
        call    ffpAdd
        jr      print_result
        align   2
case_sub:
        ld      A, '-'
        call    print_load
        call    ffpSub
        jr      print_result
        align   2
case_mul:
        ld      A, '*'
        call    print_load
        call    ffpMul
        jr      print_result
        align   2
case_div:
        ld      A, '/'
        call    print_load
        call    ffpDiv
print_result:                   ; " = DE:HL"
        call    print_equal
        jp      put_hex32

        align   2
case_cmp:                       ; "A rel B"
        call    load_ab
        call    ffpCmp
        ld      A, '='          ; the flags stay
        jr      Z, print_expr
        ld      A, '<'
        jr      C, print_expr
        ld      A, '>'

;;; Print "A op B"
;;; @param A op
;;; @clobber AF BC DE HL IX
print_expr:
        push    AF
        call    load_ab
        call    put_hex32
        call    putspace
        pop     AF
        call    putchar
        call    putspace
        ld      L, (IY+CASE_B)
        ld      H, (IY+CASE_B+1)
        ld      E, (IY+CASE_B+2)
        ld      D, (IY+CASE_B+3)
        jp      put_hex32

        align   2
case_flti:                      ; "float word = result"
        ld      HL, str_float
        call    puts
        call    load_ab
        call    put_hex16
        call    ffpFlti
        jr      print_result
        align   2
case_fltl:                      ; "float long = result"
        ld      HL, str_float
        call    print_str_a
        call    ffpFltl
        jr      print_result
        align   2
case_fixi:                      ; "int A = word"
        ld      HL, str_int
        call    print_str_a
        call    ffpFixi
        call    print_equal
        jr      put_hex16
        align   2
case_fixl:                      ; "long A = long"
        ld      HL, str_long
        call    print_str_a
        call    ffpFixl
        jr      print_result

;;; Print "A op B", and load the operands
;;; @param A op
;;; @return DE:HL A
;;; @return IX the address of B
;;; @clobber AF BC
        align   2
print_load:
        call    print_expr
;;; Load the operands
;;; @return DE:HL A
;;; @return IX the address of B
;;; @clobber BC
load_ab:
        push    IY
        pop     IX
        ld      BC, CASE_B
        add     IX, BC
        ld      L, (IY+CASE_A)
        ld      H, (IY+CASE_A+1)
        ld      E, (IY+CASE_A+2)
        ld      D, (IY+CASE_A+3)
        ret

;;; Print a string and A, and load the operands
;;; @param HL string
;;; @return DE:HL A
;;; @return IX the address of B
;;; @clobber AF BC
        align   2
print_str_a:
        call    puts
        call    load_ab
;;; Print uint32_t in hex
;;; @param DE:HL value
;;; @clobber AF
put_hex32:
        ex      DE, HL
        call    put_hex16
        ex      DE, HL
;;; Print uint16_t in hex
;;; @param HL value
;;; @clobber AF
put_hex16:
        ld      A, H
        call    put_hex8
        ld      A, L
put_hex8:
        push    AF
        rrca
        rrca
        rrca
        rrca
        call    put_hex4
        pop     AF
put_hex4:
        and     0FH
        add     A, '0'
        cp      '9'+1
        jp      C, putchar
        add     A, 'A'-'9'-1
        jp      putchar

;;; Print " = "
;;; @clobber A
        align   2
print_equal:
        call    putspace
        ld      A, '='
        call    putchar
        jp      putspace

;;; Print a NUL-terminated string
;;; @param HL string
;;; @clobber AF HL
        align   2
puts:
        ld      A, (HL)
        or      A
        ret     Z
        call    putchar
        inc     HL
        jr      puts

str_float:      db      'float ', 0
str_int:        db      'int ', 0
str_long:       db      'long ', 0

        align   2
cases:
        dw      case_add, 0000H, 3FC0H, 0000H, 4010H            ; 1.5 + 2.25
        dw      case_add, 0000H, 3FC0H, 0000H, 0C010H           ; 1.5 + -2.25
        dw      case_add, 0000H, 0BFC0H, 0000H, 0C010H
        dw      case_add, 0000H, 4010H, 0000H, 0BFC0H
        dw      case_add, 0000H, 3FC0H, 0000H, 0BFC0H           ; equal and opposite: +0
        dw      case_add, 0000H, 0000H, 0000H, 0C010H
        dw      case_add, 0000H, 0C010H, 0000H, 0000H
        dw      case_add, 0000H, 8000H, 0000H, 8000H            ; -0 + -0: +0
        dw      case_add, 0FFFFH, 3FFFH, 0001H, 3F80H           ; a carry out
        dw      case_add, 0000H, 3F80H, 8081H, 3B80H            ; aligned by 8 bits
        dw      case_add, 0000H, 3F80H, 8081H, 3780H            ; by 16
        dw      case_add, 0000H, 3F80H, 0000H, 3380H            ; by 24: too small to count
        dw      case_add, 0000H, 3F80H, 0FFFFH, 3C7FH           ; by 7
        dw      case_add, 0E6B7H, 4640H, 0E979H, 42F6H          ; 12345.678 + 123.456
        dw      case_add, 0E6B7H, 4640H, 0E979H, 0C2F6H
        dw      case_add, 0001H, 3F80H, 0000H, 0BF80H           ; all but the last bit cancel
        dw      case_add, 0FFFFH, 7F7FH, 0FFFFH, 7F7FH          ; overflow
        dw      case_add, 0FFFFH, 0FF7FH, 0000H, 0FF00H
        dw      case_add, 0001H, 0080H, 0000H, 8080H            ; underflow
        dw      case_sub, 0000H, 3FC0H, 0000H, 4010H
        dw      case_sub, 0000H, 4010H, 0000H, 3FC0H
        dw      case_sub, 0000H, 0BFC0H, 0000H, 4010H
        dw      case_sub, 0FDBH, 4049H, 0F854H, 402DH           ; pi - e
        dw      case_sub, 0000H, 3F80H, 0000H, 3400H            ; aligned by 23
        dw      case_sub, 0000H, 3F80H, 0FF00H, 3BFFH
        dw      case_sub, 8000H, 3F80H, 0001H, 3F80H            ; 7 bits cancel
        dw      case_sub, 0FDBH, 4049H, 0FDBH, 4049H
        dw      case_sub, 0000H, 0000H, 0000H, 3FC0H
        dw      case_sub, 0FFFFH, 7F7FH, 0FFFFH, 0FF7FH
        dw      case_mul, 0000H, 3FC0H, 0000H, 4020H            ; 1.5 * 2.5
        dw      case_mul, 0000H, 3FC0H, 0000H, 0C020H
        dw      case_mul, 0000H, 0BFC0H, 0000H, 0C020H
        dw      case_mul, 0FDBH, 4049H, 0F854H, 402DH
        dw      case_mul, 0FDBH, 4049H, 0FDBH, 4049H            ; a square
        dw      case_mul, 0FDBH, 0C049H, 0FDBH, 0C049H
        dw      case_mul, 00FFH, 3F80H, 0FF01H, 3F80H           ; the low bytes count
        dw      case_mul, 0E6B7H, 4640H, 0E97AH, 0C2F6H
        dw      case_mul, 0FE00H, 3FFFH, 0FE00H, 3FFFH
        dw      case_mul, 0000H, 0000H, 0000H, 0C020H
        dw      case_mul, 0000H, 0C020H, 0000H, 8000H
        dw      case_mul, 0000H, 7F00H, 0FFFFH, 3FFFH           ; just in range
        dw      case_mul, 0000H, 7F00H, 0000H, 4000H            ; overflow
        dw      case_mul, 0000H, 7F00H, 0000H, 0C000H
        dw      case_mul, 0000H, 0080H, 0000H, 3F80H            ; just in range
        dw      case_mul, 0000H, 8080H, 0000H, 3F00H            ; underflow
        dw      case_div, 0000H, 40F0H, 0000H, 4020H            ; 7.5 / 2.5
        dw      case_div, 0000H, 3F80H, 0000H, 4040H            ; 1 / 3
        dw      case_div, 0000H, 0BF80H, 0000H, 4040H
        dw      case_div, 0000H, 0C040H, 0000H, 0BF80H
        dw      case_div, 0FDBH, 4049H, 0F854H, 402DH
        dw      case_div, 0F854H, 402DH, 0FDBH, 4049H
        dw      case_div, 0E6B7H, 4640H, 0E979H, 0C2F6H
        dw      case_div, 0FDBH, 4049H, 0FDBH, 4049H
        dw      case_div, 0000H, 3F80H, 0FFFFH, 3FFFH
        dw      case_div, 0000H, 0000H, 0000H, 0C040H
        dw      case_div, 0000H, 3F80H, 0000H, 0000H            ; by zero: the largest
        dw      case_div, 0000H, 0BF80H, 0000H, 0000H
        dw      case_div, 0000H, 0000H, 0000H, 0000H
        dw      case_div, 0000H, 7F00H, 0000H, 3F00H            ; overflow
        dw      case_div, 0000H, 7F00H, 0000H, 0BF00H
        dw      case_div, 0000H, 0080H, 0000H, 3F80H            ; just in range
        dw      case_div, 0000H, 0080H, 0000H, 0C000H           ; underflow
        dw      case_cmp, 0000H, 3FC0H, 0000H, 4020H
        dw      case_cmp, 0000H, 4020H, 0000H, 3FC0H
        dw      case_cmp, 0000H, 4020H, 0000H, 4020H
        dw      case_cmp, 0000H, 0C020H, 0000H, 0BFC0H
        dw      case_cmp, 0000H, 0BFC0H, 0000H, 0C020H
        dw      case_cmp, 0000H, 0C020H, 0000H, 0C020H
        dw      case_cmp, 0000H, 0BFC0H, 0000H, 3FC0H
        dw      case_cmp, 0000H, 3FC0H, 0000H, 0BFC0H
        dw      case_cmp, 0000H, 0000H, 0000H, 8000H            ; 0 = -0
        dw      case_cmp, 0000H, 0000H, 0000H, 0BFC0H
        dw      case_cmp, 0000H, 0000H, 0000H, 3FC0H
        dw      case_cmp, 8000H, 3F80H, 7FFFH, 3F80H            ; the low words decide
        dw      case_cmp, 8000H, 0BF80H, 7FFFH, 0BF80H
        dw      case_flti, 0000H, 0000H, 0, 0
        dw      case_flti, 0001H, 0000H, 0, 0
        dw      case_flti, 0FFFFH, 0000H, 0, 0                  ; -1
        dw      case_flti, 012CH, 0000H, 0, 0                   ; 300
        dw      case_flti, 7FFFH, 0000H, 0, 0
        dw      case_flti, 8000H, 0000H, 0, 0                   ; -32768
        dw      case_flti, 3039H, 0000H, 0, 0                   ; 12345
        dw      case_fltl, 0000H, 0000H, 0, 0
        dw      case_fltl, 0001H, 0000H, 0, 0
        dw      case_fltl, 0FFFFH, 0FFFFH, 0, 0
        dw      case_fltl, 0CD15H, 075BH, 0, 0                  ; 123456789
        dw      case_fltl, 32EBH, 0F8A4H, 0, 0                  ; -123456789
        dw      case_fltl, 0FFFFH, 7FFFH, 0, 0
        dw      case_fltl, 0000H, 8000H, 0, 0
        dw      case_fltl, 2345H, 0001H, 0, 0
        dw      case_fltl, 0000H, 0FFFFH, 0, 0
        dw      case_fixi, 0000H, 0000H, 0, 0
        dw      case_fixi, 0FFFFH, 3F7FH, 0, 0                  ; just below 1
        dw      case_fixi, 0000H, 4020H, 0, 0                   ; 2.5
        dw      case_fixi, 0000H, 0C020H, 0, 0
        dw      case_fixi, 0FFFFH, 46FFH, 0, 0                  ; just below 32768
        dw      case_fixi, 0000H, 4700H, 0, 0
        dw      case_fixi, 0E6B7H, 4640H, 0, 0                  ; 12345.678
        dw      case_fixi, 0000H, 0C700H, 0, 0                  ; -32768
        dw      case_fixi, 0000H, 0C780H, 0, 0
        dw      case_fixl, 0FFFFH, 3F7FH, 0, 0
        dw      case_fixl, 0000H, 4020H, 0, 0
        dw      case_fixl, 0000H, 0C020H, 0, 0
        dw      case_fixl, 79A3H, 4CEBH, 0, 0                   ; 123456792
        dw      case_fixl, 79A3H, 0CCEBH, 0, 0
        dw      case_fixl, 00FFH, 4780H, 0, 0                   ; 65537.99
        dw      case_fixl, 0E6B7H, 0C640H, 0, 0
        dw      case_fixl, 0FFFFH, 4EFFH, 0, 0
        dw      case_fixl, 0000H, 4F00H, 0, 0                   ; 2^31
        dw      case_fixl, 0000H, 0CF00H, 0, 0
        dw      case_fixl, 0000H, 0CF80H, 0, 0
        dw      0
