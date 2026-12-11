;;; -*- mode: asm; mode: flyspell-prog; -*-
;;; The Z8 floating point library of ZiLOG technical notes TN0001
;;; "Floating Point Routines", TN0002 "Floating Point
;;; Addition/Subtraction", TN0003 "Floating Point Multiplication" and
;;; TN0004 "Floating Point Division" (TN000x01-0603, Andrei Kovalev,
;;; 2001), converted from the notes' source archives as Zilog served
;;; them, now on the Wayback Machine:
;;;   http://www.zilog.com:80/docs/z8/appnotes/tn0001-sc01.zip  sha256 728702049b13bfe9352961b7dd9eb86f4c27a0b5fb8bd129ad61d54bcf9a9f60
;;;   http://www.zilog.com:80/docs/z8/appnotes/tn0002-sc01.zip  sha256 23a3fab0252240f79a1afb9a438b8ce3181859293eb34a6bdf5863f6facdefb9
;;;   http://www.zilog.com:80/docs/z8/appnotes/tn0003-sc01.zip  sha256 6e3ed76c6a01fb8997f3dc3fa64c223151271ac57d915c8e5748d1cd891e6d2c
;;;   http://www.zilog.com:80/docs/z8/appnotes/tn0004-sc01.zip  sha256 70763287f224954dc69106307e5dcf5e0534e9e4091c23ef2cdaa537840450a6
;;; Each archive's source matches the listing printed in its note.
;;;
;;; A float is four working registers, the exponent byte first: operand
;;; A is AE,A0,A1,A2 and B is BE,B0,B1,B2, and every routine returns in
;;; A. The library takes the whole working register group; fplib.inc's
;;; names are spelled out as the registers they stand for:
;;;   AE R0   A0 R1   A1 R2   A2 R3    S0 R4   S1 R5   S2 R6   FPX1 R7
;;;   BE R8   B0 R9   B1 R10  B2 R11   FPX2 R12  TEMP R13  CNT R14  ATMP R15
;;; The includer defines FLAGS. Changes to the archives' text, each
;;; marked in a comment: the four sources are joined, so "include
;;; fplib.inc" lines are comments, the second zero_result and z8fpOVR
;;; are comments, and five JRs that reach another note's code are JPs;
;;; TN0001's undefined z8fp_ovr is z8fpOVR; OVF, undefined too, is the
;;; error flag fplib.inc names. fplib.inc's GLOBAL line and its FPLDA
;;; and FPLDB macros are left out.
;;;
;;; The lines marked FIX correct z8fpAdd, without which
;;; samples/arith/fmandel.c comes out garbled: it returned 0 for A+0,
;;; its exponent alignment rotated A through C so the bits it shifted
;;; out came back at the top, and with equal exponents and mixed signs
;;; a positive result took B's sign. The library truncates: products
;;; are within an ulp, sums within a few.

;;; fplib.inc
FP_BASE:        equ     80h
; error indication settings
ER_REG:         equ     FLAGS
ER_FLAG:        equ     80H
OVF:            equ     ER_FLAG

; include "fplib.inc"

;* ---------------------------------------------------------------------------
; Floating Point to Integer conversion routine.
; Parameter A = (AE, A0, A1, A2) - 32 bit float number to convert to integer.
; Return value is 16 bit integer in least significant bytes of operand A = (A1,
; A2)
;
; Numbers in the module range from 1 to 32768 can be converted. Numbers that
; are lower than 1 are converted to 0. In case number is out of the 16-bit
; range, overflow flag is set, no conversion takes place.
;
z8fpInt:
        clr     R5
        ld      R6, #1          ; explicit 1
        rlc     R3
        rlc     R2
        rlc     R1              ; to restore exponent
        rlc     R0              ; C = sign
        rlc     R15             ; ATMP.0 = sign
        cp      R0, #7Fh
        jr      C, int_zero     ; exponent is less than 0, write 0
        cp      R0, #8Eh
        jr      NC, z8_ovr      ; exponent is greater than 15
        sub     R0, #7Fh
        jr      Z, int_done
int_r:
        rlc     R3
        rlc     R2
        rlc     R1              ; moving mantissa
        rlc     R6
        rlc     R5              ; to produce integer
        djnz    R0, int_r       ; until exponent is 0
int_done:
        ld      R2, R5
        ld      R3, R6
        ret

int_zero:
        clr     R2
        clr     R3
        ret

z8_ovr:
        or      FLAGS, #OVF
        ret

;* ---------------------------------------------------------------------------
; Integer to Floating Point Representation conversion routine.
; Parameter A = (A1, A2) - 16 bit integer to convert.
; Result is 24 bit value in operand A = (AE, A0, A1, A2)
z8fpFlo:
        ld      R0, #FP_BASE + 22
        clr     R1
        rlc     R2              ; sign out
        rrc     R0              ; write sign
        jr      nc, flo_pos
        or      R1, #80h        ; store LSB of AE
flo_pos:
        rcf
        rrc     R2
        jr      z8fpNorm        ; proceed to normalization

;* ---------------------------------------------------------------------------
; Normalization routine for floating point format
; Normal floating number format:
;       seee eeee e.xxx xxxx xxxx xxxx xxxx xxxx
; Parameter is a value in operand A location, the value to be normalized.
; Normalization assumes 0 at MSB. The routine is used internally by other
; floating point routines, often as a final step of every mathematical function
; in this series of ZAP Notes. Operand in location A is normalized. The
; function contains check section which determines if the normalization is
; necessary and the normalization cycle that aligns the mantissa
; and adjusts the exponent in due order.
z8fpNorm:
        rcf                     ; to intermediate format first
        rlc     R1
        rlc     R0
        rlc     R13             ; TEMP.0 = sign
        rcf
        rrc     R1              ; for normalization assume MSB=0!

do_norm:
        rcf
; rounded normalization suppose that LSB was computed and set
; before in a calling routine, must ensure that this cycle is
; the last norm cycle!
do_norm_rounded:
        rlc     R3
        rlc     R2
        rlc     R1
        dec     R0
        jp      Z, z8fpOVR      ; overflow (was z8fp_ovr)

        cp      R1, #0
        jr      nz, check_norm
        cp      R2, #0
        jr      nz, check_norm
        cp      R3, #0
        jr      z, zero_result  ; three zeros - finishing normalize

check_norm:
        tm      R1, #80h        ; check if normalized
        jr      z, do_norm

end_norm:
        rlc     R1              ; restore IEEE 754 format
        rrc     R13
        rrc     R0
        rrc     R1
        ret

zero_result:
        clr     R0              ; zero to be returned as a result
        ret

; include "fplib.inc"

;*----------------------------------------------------------------------------
; 32 bit floating point SUBTRACTION
; Parameter A Ã the number from which other operand is subtracted
; Parameter B Ã the number to subtract
;
; Return:       A = A - B
;
; Makes call to z8fpAdd to add B with inverse sign.
; FIX: z8fpAdd returns A when B is 0, not zero_result's 0
add_ret:
        ret

z8fpSub:
        xor     R8, #80h        ; change sign of second operand
; Note: addition routine MUST follow.


;*----------------------------------------------------------------------------
; 32 bit floating point ADDITION
; Parameter A = addee 1
; Parameter B = addee 2
;
; Return: A = SUM = A+B
;
z8fpAdd:
        tm      R8, #7FH        ; test zero
        jr      Z, add_ret      ; FIX: was zero_result

; to intermediate format
        clr     R13             ; init temporary
        rcf
        rlc     R1
        rlc     R0
        rlc     R13             ; TEMP.1 = sign A
        scf
        rrc     R1              ; for normal value MSB=1!
        rcf
        rlc     R9
        rlc     R8
        rlc     R13             ; TEMP.0 = sign B
        scf
        rrc     R9              ; make MSB explicit
; (for normal value MSB=1!)
        cp      R0, #0
        jr      z, add_swap     ; A=0, load B to A

        cp      R0, R8
        jr      c, add_shift_A  ; AE<BE

add_swap:
        ld      R15, R0         ; load A with lower value
        ld      R0, R8
        ld      R8, R15
        ld      R15, R1
        ld      R1, R9
        ld      R9, R15
        ld      R15, R2
        ld      R2, R10
        ld      R10, R15
        ld      R15, R3
        ld      R3, R11
        ld      R11, R15
        rrc     R13             ; TEMP.0 = sign B, C = sign A
        jr      NC, add_shift_A
        or      R13, #2         ; TEMP.1 = sign A

add_shift_A:

        cp      R8, #0
        jr      nz, add_l1      ; A=0, no shift needed, return
        rrc     R13             ; make TEMP.0 = sign A
        jp      end_norm        ; restore A format and return

add_l1:
; both AE and BE exponents are unsigned integers
; exception is 0 where either of them can be 0
        ld      R14, R8
        sub     R14, R0         ; cnt = number of shifts
; if difference within AE and BE is more than 24 (3 bytes shift)
; we make no addition returning greater number
        jr      z, add_oper

add_sh:
        rcf                     ; FIX: shift, not rotate, through C
        rrc     R1
        rrc     R2
        rrc     R3
        inc     R0
        djnz    R14,add_sh

add_oper:
        rcf
        tm      R13, #1         ; test B sign
        jr      z, add_s2
        com     R11
        com     R10
        com     R9
        scf                     ; to make B in inverse code
add_s2:
        rrc     R9              ; shift to install the sign
        rrc     R10
        rrc     R11

        rcf
        tm      R13, #2         ; test A sign
        jr      z, add_s1
        com     R3
        com     R2
        com     R1
        scf                     ; to make A in inverse code
add_s1:
        rrc     R1              ; shift to install the sign
        rrc     R2
        rrc     R3
        inc     R0              ; adjust A's exponent

; Two stages of addition:
; I. The Addition itself of inverse codes.
        add     R3, R11
        adc     R2, R10
        adc     R1, R9
; II. Finish the addition:
; 1) Add carry for cycling adder of inverse codes.
; 2) Rounding: since the lowest bit gets lost, use it now for rounding
; NOTE: in case when no overflow occurs must decrement the 1
        adc     R3, #0
        adc     R2, #0
        adc     R1, #0
; Result adjust is only needed in case of overflow.
; Operand sign test, tests if signs are equal
        ld      R15, R13
        rr      R15             ; ATMP.0 = A sign
        xor     R15, R13        ; xor TEMP.0 = B sign
        and     R15, #1         ; mask low bit,
; Z is equal to the result sign
        jr      nz, add_dsgn    ; different signs
; equal signs, overflow is possible
; Operand and result sign equality test
        ld      R15, R1
        rl      R15             ; ATMP.0 = result sign
        and     R15, #1         ; mask low bit
        xor     R15, R13        ; xor TEMP.0 = B sign
        jr      z, add_dsgn     ; result sign is equal to B's,
; no overflow
; sign of result is opposite to signs of operands, overflow adjust
        tm      R13, #1         ; test if sign is minus
        rcf                     ; assume plus
        jr      z, add_ovad     ; do adjust
        scf                     ; sign is minus
add_ovad:        ; overflow adjust:
        rrc     R1              ; shift to install the proper sign
        rrc     R2              ; and escape overflow condition
        rrc     R3
        inc     R0              ; adjust A's exponent
add_dsgn:
        and     R13, #0FEh      ; FIX: TEMP.0 = sign of a positive result

        tm      R1, #80H        ; for inverse code
        jr      z, add_done
        com     R3              ; negative must be inverted
        com     R2              ; again to direct code
        com     R1
        scf
        rlc     R13             ; save A sign to TEMP.0

add_done:
        jp      do_norm         ; number is not normalized
; need to check for normalization here - give control to normalization routine


; include "fplib.inc"

;*----------------------------------------------------------------------------
; 32 bit floating point MULTIPLICATION
;
; Return: A = A*B
;
; 01.05.01 10:45
; Timing: 320us @ 12 MHz
; ROM Size: 73 bytes
; @func FLOAT | z8fpMul | Floating Point Multiplication
; @parm FLOAT | A | Multiplicand
; @parm FLOAT | B | Multiplier
; @rdesc Product of A and B
z8fpMul:

        cp      R0, #0
        jp      z, zero_result  ; A = 0 = result of multiplication (was jr)
        cp      R8, #0
        jp      z, zero_result  ; need to clear? (was jr)

        clr     R13             ; init temporary
; to intermediate format
        rcf
        rlc     R1
        rlc     R0
        rlc     R13             ; TEMP.1 = sign A
        scf
        rrc     R1              ; for normal value MSB=1!
        rcf
        rlc     R9
        rlc     R8
        rlc     R13             ; TEMP.0 = sign B
        scf
        rrc     R9              ; make MSB explicit (for normal value MSB=1!)

; determine result sign
        ld      R15, R13        ; TEMP.0 = B sign
        rr      R15             ; ATMP.0 = A sign
        xor     R13, R15        ; TEMP.0 = S sign

; Algorithm scheme
; A S B
; 1. S = 0, CNT = 24
; 2. if B.0 then S += A
; 3. S (C)
; 4. B (C)
; 5. if --CNT 0 then 2
; 6. A = S

        clr     R6
        clr     R5
        clr     R4

        ld      R14,#24
mul_cycle:
        rcf
        tm      R11, #1         ; test operand 2
        jr      Z, add_shift
        add     R6, R3          ; add
        adc     R5, R2
        adc     R4, R1
add_shift:
        rrc     R4              ; shift partial product
        rrc     R5
        rrc     R6
        rrc     R9
        rrc     R10
        rrc     R11
        djnz    R14, mul_cycle

; @comm
; Resulting exponent computation.
; both lay within 0 and 255
; Overflow is when by multiplication exponents are both large;
; underflow is when by multiplication exponents are both small.
; For normal operation following SUB and ADD must either
; have both carries set or no carries set.

        sub     R0, #FP_BASE-2  ; subtract characteristic
        jr      C, mul_undercheck

        add     R0, R8          ; add exponents
        jr      C, z8fpOVR
        jr      load_result

mul_undercheck:
        add     R0, R8          ; add exponents
        jr      NC, z8fpOVR     ; UNR

load_result:
        ld      R1, R4
        ld      R2, R5
        ld      R3, R6

        tm      R1, #80H        ; check if normalized
        scf                     ; straightforward rounding
        jp      z, do_norm_rounded ; trick for direct rounding (was jr)
        jp      end_norm

; overflow
z8fpOVR:
        or      FLAGS, #OVF
; restore the operand A or not?
        ret
;zero_result:                   ; duplicate of TN0001's
;       clr     R0
;       ret

; include "fplib.inc"

;*----------------------------------------------------------------------------
; 32 bit floating point DIVISION
;
; Return: A = A/B
;
; Returns the result of division
; Division by 0 is tested, causes OV flag of FLAGS register to be set.
; In this case the initial operands remain unchanged.
;
; Test overflow and underflow conditions
; 1) divide a large number by a small number.
; 2) divide a small number by a large number.
z8fpDiv:
        cp      R0, #0
        jp      z, zero_result  ; (was jr)
        cp      R8, #0
        jr      z, z8fpOVR

; to intermediate format
        clr     R13             ; init temporary
        rcf
        rlc     R1
        rlc     R0
        rlc     R13             ; TEMP.1 = sign A
        scf
        rrc     R1              ; for normal value MSB=1!
        rcf
        rlc     R9
        rlc     R8
        rlc     R13             ; TEMP.0 = sign B
        scf
        rrc     R9              ; make MSB explicit
; (for normal value MSB=1!)
; determine result sign
        ld      R15, R13        ; TEMP.0 = B sign
        rr      R15             ; ATMP.0 = A sign
        xor     R13, R15        ; TEMP.0 = S sign

; S = A/B               algorithm

; 1) A=dividend, S=0, B=divisor, CNT=24
; 2) 1<<<A
; 3) S = S - B
; 4) if S <-0; S=S+B else Q<-1
; 5) if CNT0 then 2
; result is left aligned in A
        clr     R4
        clr     R5
        clr     R6
        ld      R14, #24

; rcf
; rlc ATMP ; prepare extra borrow bit
div_cycle:
        sub     R3, R11         ; subtract
        sbc     R2, R10
        sbc     R1, R9
        ccf                     ; result bit = !C

; If there was carry, that is borrow, we need to write 0
; to result and to restore the dividend (A).
; However if a significant bit was shifted out, we need
; to adjust the result.
        tm      R15, #1         ; check last borrow state
        jr      z, div_borrow_check
        scf
        jr      div_shift

div_borrow_check:
        jr      C, div_shift    ; write if 1
        add     R3, R11         ; restore
        adc     R2, R10
        adc     R1, R9
        rcf                     ; value = 0

div_shift:
        rlc     R6              ; shift the result bit into result
        rlc     R5
        rlc     R4

        rlc     R3              ; shift dividend
        rlc     R2
        rlc     R1
        rlc     R15             ; save carry if any

        djnz    R14, div_cycle
; Resulting exponent computation. Both lay within 0 and 255.
; Overflow is when by division divisor exponent (EB) is small
; and dividend exponent (EA) is large EB >> EA;
; underflow is when by division divisor exponent (EB) is large
; and dividend exponent (EA) is small: EB EA.
; For normal operation following SUB and ADD must either
; have both carries set or no carries set.
        sub     R0, #FP_BASE+1
        jr      C, div_undercheck

        sub     R0, R8          ; subtract exponents
        jr      NC, z8fpOVR     ; no borrow indicates underflow
        jr      load_result

div_undercheck:
        sub     R0, R8          ; subtract exponents
        jr      C, z8fpOVR      ; borrow indicates underflow

        ld      R1, R4          ; load_result
        ld      R2, R5
        ld      R3, R6

        tm      R1, #80H        ; check if normalized
        scf                     ; straightforward rounding
        jp      z, do_norm_rounded ; trick for direct rounding (was jr)
        jp      end_norm
;z8fpOVR:                       ; duplicate of TN0003's
;       or      FLAGS, #OVF
; restore the operand A or not?
;       ret

