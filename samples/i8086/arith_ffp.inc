;;; -*- mode: asm; mode: flyspell-prog; -*-
;;; Call every entry of our own fast floating point, ffp.asm, on the
;;; cases of ../arith/arith_ffp.py, and print the results as the hex of
;;; their bits, which must match ../arith/arith_ffp.golden.

;;; Print every case
;;; @clobber AX BX CX DX SI DI
arith_ffp:
        mov     si, cases
arith_ffp_loop:
        mov     ax, [si]
        or      ax, ax
        jz      arith_ffp_exit
        call    ax
        call    newline
        add     si, CASE_SIZE
        jmp     arith_ffp_loop
arith_ffp_exit:
        ret

;;; A case, which SI points to: its routine below, and A and B, the high
;;; word first
CASE_A:         equ     2
CASE_B:         equ     6
CASE_SIZE:      equ     10

        align   2
case_add:
        mov     al, '+'
        mov     di, ffpAdd
        jmp     case_binary
case_sub:
        mov     al, '-'
        mov     di, ffpSub
        jmp     case_binary
case_mul:
        mov     al, '*'
        mov     di, ffpMul
        jmp     case_binary
case_div:
        mov     al, '/'
        mov     di, ffpDiv
case_binary:                    ; "A op B = result"
        call    print_expr
        call    load_ab
        call    di
print_result:
        call    print_equal
        jmp     print_hex32

        align   2
case_cmp:                       ; "A rel B"
        call    load_ab
        call    ffpCmp
        mov     al, '<'
        jl      print_expr
        mov     al, '='
        je      print_expr
        mov     al, '>'

;;; Print "A op B"
;;; @param AL op
;;; @clobber AX BX CX DX
print_expr:
        push    ax
        call    load_ab
        call    print_hex32
        call    putspace
        pop     ax
        call    putchar
        call    putspace
        mov     dx, [si+CASE_B]
        mov     ax, [si+CASE_B+2]
        jmp     print_hex32

        align   2
case_flti:                      ; "float word = result"
        mov     bx, str_float
        call    print_str
        mov     ax, [si+CASE_A+2]
        call    print_hex16
        mov     ax, [si+CASE_A+2]
        call    ffpFlti
        jmp     print_result
case_fltl:                      ; "float long = result"
        mov     bx, str_float
        call    print_str_a
        call    ffpFltl
        jmp     print_result
case_fixi:                      ; "int A = word"
        mov     bx, str_int
        call    print_str_a
        call    ffpFixi
        call    print_equal
        jmp     print_hex16
case_fixl:                      ; "long A = long"
        mov     bx, str_long
        call    print_str_a
        call    ffpFixl
        jmp     print_result

;;; Print a string and A, and load the operands
;;; @param BX string
;;; @return DX:AX A
;;; @return CX:BX B
print_str_a:
        call    print_str
        call    load_ab
        call    print_hex32

;;; Load the operands
;;; @return DX:AX A
;;; @return CX:BX B
load_ab:
        mov     dx, [si+CASE_A]
        mov     ax, [si+CASE_A+2]
        mov     cx, [si+CASE_B]
        mov     bx, [si+CASE_B+2]
        ret

;;; Print " = "
print_equal:
        call    putspace
        push    ax
        mov     al, '='
        call    putchar
        pop     ax
        jmp     putspace

;;; Print a string that ends with 0
;;; @param BX string
;;; @clobber AL BX
print_str:
        mov     al, [bx]
        or      al, al
        jz      print_str_exit
        call    putchar
        inc     bx
        jmp     print_str
print_str_exit:
        ret

;;; Print 8 hex digits
;;; @param DX:AX value
;;; @clobber AX BX CX
print_hex32:
        push    ax
        mov     ax, dx
        call    print_hex16
        pop     ax
;;; Print 4 hex digits
;;; @param AX value
;;; @clobber AX BX CX
print_hex16:
        mov     bx, ax
        mov     ch, 4
print_hex16_loop:
        mov     cl, 4
        rol     bx, cl
        mov     al, bl
        and     al, 0FH
        add     al, '0'
        cmp     al, '9'
        jbe     print_hex16_digit
        add     al, 'A'-'9'-1
print_hex16_digit:
        call    putchar
        dec     ch
        jnz     print_hex16_loop
        ret

str_float:      db      'float ', 0
str_int:        db      'int ', 0
str_long:       db      'long ', 0

        align   2
cases:
        dw      case_add, 03FC0H, 00000H, 04010H, 00000H; 1.5 + 2.25
        dw      case_add, 03FC0H, 00000H, 0C010H, 00000H; 1.5 + -2.25
        dw      case_add, 0BFC0H, 00000H, 0C010H, 00000H
        dw      case_add, 04010H, 00000H, 0BFC0H, 00000H
        dw      case_add, 03FC0H, 00000H, 0BFC0H, 00000H; equal and opposite: +0
        dw      case_add, 00000H, 00000H, 0C010H, 00000H
        dw      case_add, 0C010H, 00000H, 00000H, 00000H
        dw      case_add, 08000H, 00000H, 08000H, 00000H; -0 + -0: +0
        dw      case_add, 03FFFH, 0FFFFH, 03F80H, 00001H; a carry out
        dw      case_add, 03F80H, 00000H, 03B80H, 08081H; aligned by 8 bits
        dw      case_add, 03F80H, 00000H, 03780H, 08081H; by 16
        dw      case_add, 03F80H, 00000H, 03380H, 00000H; by 24: too small to count
        dw      case_add, 03F80H, 00000H, 03C7FH, 0FFFFH; by 7
        dw      case_add, 04640H, 0E6B7H, 042F6H, 0E979H; 12345.678 + 123.456
        dw      case_add, 04640H, 0E6B7H, 0C2F6H, 0E979H
        dw      case_add, 03F80H, 00001H, 0BF80H, 00000H; all but the last bit cancel
        dw      case_add, 07F7FH, 0FFFFH, 07F7FH, 0FFFFH; overflow
        dw      case_add, 0FF7FH, 0FFFFH, 0FF00H, 00000H
        dw      case_add, 00080H, 00001H, 08080H, 00000H; underflow
        dw      case_sub, 03FC0H, 00000H, 04010H, 00000H
        dw      case_sub, 04010H, 00000H, 03FC0H, 00000H
        dw      case_sub, 0BFC0H, 00000H, 04010H, 00000H
        dw      case_sub, 04049H, 00FDBH, 0402DH, 0F854H; pi - e
        dw      case_sub, 03F80H, 00000H, 03400H, 00000H; aligned by 23
        dw      case_sub, 03F80H, 00000H, 03BFFH, 0FF00H
        dw      case_sub, 03F80H, 08000H, 03F80H, 00001H; 7 bits cancel
        dw      case_sub, 04049H, 00FDBH, 04049H, 00FDBH
        dw      case_sub, 00000H, 00000H, 03FC0H, 00000H
        dw      case_sub, 07F7FH, 0FFFFH, 0FF7FH, 0FFFFH
        dw      case_mul, 03FC0H, 00000H, 04020H, 00000H; 1.5 * 2.5
        dw      case_mul, 03FC0H, 00000H, 0C020H, 00000H
        dw      case_mul, 0BFC0H, 00000H, 0C020H, 00000H
        dw      case_mul, 04049H, 00FDBH, 0402DH, 0F854H
        dw      case_mul, 04049H, 00FDBH, 04049H, 00FDBH; a square
        dw      case_mul, 0C049H, 00FDBH, 0C049H, 00FDBH
        dw      case_mul, 03F80H, 000FFH, 03F80H, 0FF01H; the low bytes count
        dw      case_mul, 04640H, 0E6B7H, 0C2F6H, 0E97AH
        dw      case_mul, 03FFFH, 0FE00H, 03FFFH, 0FE00H
        dw      case_mul, 00000H, 00000H, 0C020H, 00000H
        dw      case_mul, 0C020H, 00000H, 08000H, 00000H
        dw      case_mul, 07F00H, 00000H, 03FFFH, 0FFFFH; just in range
        dw      case_mul, 07F00H, 00000H, 04000H, 00000H; overflow
        dw      case_mul, 07F00H, 00000H, 0C000H, 00000H
        dw      case_mul, 00080H, 00000H, 03F80H, 00000H; just in range
        dw      case_mul, 08080H, 00000H, 03F00H, 00000H; underflow
        dw      case_div, 040F0H, 00000H, 04020H, 00000H; 7.5 / 2.5
        dw      case_div, 03F80H, 00000H, 04040H, 00000H; 1 / 3
        dw      case_div, 0BF80H, 00000H, 04040H, 00000H
        dw      case_div, 0C040H, 00000H, 0BF80H, 00000H
        dw      case_div, 04049H, 00FDBH, 0402DH, 0F854H
        dw      case_div, 0402DH, 0F854H, 04049H, 00FDBH
        dw      case_div, 04640H, 0E6B7H, 0C2F6H, 0E979H
        dw      case_div, 04049H, 00FDBH, 04049H, 00FDBH
        dw      case_div, 03F80H, 00000H, 03FFFH, 0FFFFH
        dw      case_div, 00000H, 00000H, 0C040H, 00000H
        dw      case_div, 03F80H, 00000H, 00000H, 00000H; by zero: the largest
        dw      case_div, 0BF80H, 00000H, 00000H, 00000H
        dw      case_div, 00000H, 00000H, 00000H, 00000H
        dw      case_div, 07F00H, 00000H, 03F00H, 00000H; overflow
        dw      case_div, 07F00H, 00000H, 0BF00H, 00000H
        dw      case_div, 00080H, 00000H, 03F80H, 00000H; just in range
        dw      case_div, 00080H, 00000H, 0C000H, 00000H; underflow
        dw      case_cmp, 03FC0H, 00000H, 04020H, 00000H
        dw      case_cmp, 04020H, 00000H, 03FC0H, 00000H
        dw      case_cmp, 04020H, 00000H, 04020H, 00000H
        dw      case_cmp, 0C020H, 00000H, 0BFC0H, 00000H
        dw      case_cmp, 0BFC0H, 00000H, 0C020H, 00000H
        dw      case_cmp, 0C020H, 00000H, 0C020H, 00000H
        dw      case_cmp, 0BFC0H, 00000H, 03FC0H, 00000H
        dw      case_cmp, 03FC0H, 00000H, 0BFC0H, 00000H
        dw      case_cmp, 00000H, 00000H, 08000H, 00000H; 0 = -0
        dw      case_cmp, 00000H, 00000H, 0BFC0H, 00000H
        dw      case_cmp, 00000H, 00000H, 03FC0H, 00000H
        dw      case_cmp, 03F80H, 08000H, 03F80H, 07FFFH; the low words decide
        dw      case_cmp, 0BF80H, 08000H, 0BF80H, 07FFFH
        dw      case_flti, 00000H, 00000H, 0, 0
        dw      case_flti, 00000H, 00001H, 0, 0
        dw      case_flti, 00000H, 0FFFFH, 0, 0         ; -1
        dw      case_flti, 00000H, 0012CH, 0, 0         ; 300
        dw      case_flti, 00000H, 07FFFH, 0, 0
        dw      case_flti, 00000H, 08000H, 0, 0         ; -32768
        dw      case_flti, 00000H, 03039H, 0, 0         ; 12345
        dw      case_fltl, 00000H, 00000H, 0, 0
        dw      case_fltl, 00000H, 00001H, 0, 0
        dw      case_fltl, 0FFFFH, 0FFFFH, 0, 0
        dw      case_fltl, 0075BH, 0CD15H, 0, 0         ; 123456789
        dw      case_fltl, 0F8A4H, 032EBH, 0, 0         ; -123456789
        dw      case_fltl, 07FFFH, 0FFFFH, 0, 0
        dw      case_fltl, 08000H, 00000H, 0, 0
        dw      case_fltl, 00001H, 02345H, 0, 0
        dw      case_fltl, 0FFFFH, 00000H, 0, 0
        dw      case_fixi, 00000H, 00000H, 0, 0
        dw      case_fixi, 03F7FH, 0FFFFH, 0, 0         ; just below 1
        dw      case_fixi, 04020H, 00000H, 0, 0         ; 2.5
        dw      case_fixi, 0C020H, 00000H, 0, 0
        dw      case_fixi, 046FFH, 0FFFFH, 0, 0         ; just below 32768
        dw      case_fixi, 04700H, 00000H, 0, 0
        dw      case_fixi, 04640H, 0E6B7H, 0, 0         ; 12345.678
        dw      case_fixi, 0C700H, 00000H, 0, 0         ; -32768
        dw      case_fixi, 0C780H, 00000H, 0, 0
        dw      case_fixl, 03F7FH, 0FFFFH, 0, 0
        dw      case_fixl, 04020H, 00000H, 0, 0
        dw      case_fixl, 0C020H, 00000H, 0, 0
        dw      case_fixl, 04CEBH, 079A3H, 0, 0         ; 123456792
        dw      case_fixl, 0CCEBH, 079A3H, 0, 0
        dw      case_fixl, 04780H, 000FFH, 0, 0         ; 65537.99
        dw      case_fixl, 0C640H, 0E6B7H, 0, 0
        dw      case_fixl, 04EFFH, 0FFFFH, 0, 0
        dw      case_fixl, 04F00H, 00000H, 0, 0         ; 2^31
        dw      case_fixl, 0CF00H, 00000H, 0, 0
        dw      case_fixl, 0CF80H, 00000H, 0, 0
        dw      0
