;;; -*- mode: asm; mode: flyspell-prog; -*-
;;; Zilog's Z8 floating point library, ../z8/z8fp.inc, ported to the
;;; 8086: the same format, the same algorithms (a shift-and-add
;;; multiply and a shift-and-subtract divide, no MUL or DIV) and the
;;; same three z8fpAdd fixes, marked FIX. Each Z8 instruction becomes
;;; its 8086 counterpart, RLC/RRC as RCL/RCR, RL/RR as ROL/ROR and DJNZ
;;; as DEC/JNZ, except that a byte pair rotated, added or tested
;;; together becomes one word instruction, and the swap of A and B is
;;; XCHG. A conditional jump that does not reach goes through a JMP.
;;;
;;; The Z8's working registers map to the 8086's:
;;;   AE R0  DH   A0 R1  DL   A1:A2 R2:R3   SI   S0 R4  CH   S1:S2 R5:R6 BP
;;;   BE R8  BH   B0 R9  BL   B1:B2 R10:R11 DI   TEMP R13 AL  CNT R14 CL
;;;   ATMP R15 AH
;;; so a float, exponent byte first on the Z8, is the IEEE single in DX:SI
;;; for A and BX:DI for B, as an 8086 stores it, the low word first.
;;; Every routine returns in A and may change all of AX, BX, CX, DX,
;;; SI, DI and BP. The Z8 error flag, FLAGS' C, is the 8086's CF: set
;;; on overflow, otherwise undefined; z8fpAdd of B=0 returns the Z8
;;; caller's C but clears CF.
;;;
;;; Unlike the Z8's TM, AND, OR and XOR, the 8086's TEST, AND, OR and
;;; XOR clear CF. Where a carry passes a test (z8fpAdd, z8fpMul,
;;; z8fpDiv), CF is cleared by the test itself or set after it; in
;;; div_cycle the test of the last borrow comes after the check of the
;;; quotient bit. Clearing a register is a MOV, as CLR leaves the flags.

FP_BASE:        equ     80h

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
        align   2
z8fpInt:
        mov     bp, 1           ; explicit 1
        rcl     si, 1
        rcl     dx, 1           ; to restore exponent, C = sign
        rcl     ah, 1           ; ATMP.0 = sign
        cmp     dh, 7Fh
        jc      int_zero        ; exponent is less than 0, write 0
        cmp     dh, 8Eh
        jnc     z8_ovr          ; exponent is greater than 15
        sub     dh, 7Fh
        jz      int_done
int_r:
        rcl     si, 1
        rcl     dl, 1           ; moving mantissa
        rcl     bp, 1           ; to produce integer
        dec     dh
        jnz     int_r           ; until exponent is 0
int_done:
        mov     si, bp
        ret

int_zero:
        mov     si, 0
        ret

z8_ovr:
        stc
        ret

;* ---------------------------------------------------------------------------
; Integer to Floating Point Representation conversion routine.
; Parameter A = (A1, A2) - 16 bit integer to convert.
; Result is 24 bit value in operand A = (AE, A0, A1, A2)
        align   2
z8fpFlo:
        mov     dh, FP_BASE + 22
        mov     dl, 0
        rcl     si, 1           ; sign out
        rcr     dh, 1           ; write sign
        jnc     flo_pos
        or      dl, 80h         ; store LSB of AE
flo_pos:
        clc
        rcr     si, 1
        jmp     z8fpNorm        ; proceed to normalization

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
        align   2
z8fpNorm:
        clc                     ; to intermediate format first
        rcl     dx, 1
        rcl     al, 1           ; TEMP.0 = sign
        clc
        rcr     dl, 1           ; for normalization assume MSB=0!

do_norm:
        clc
; rounded normalization suppose that LSB was computed and set
; before in a calling routine, must ensure that this cycle is
; the last norm cycle!
do_norm_rounded:
        rcl     si, 1
        rcl     dl, 1
        dec     dh
        jz      z8_ovr          ; overflow (z8fpOVR's code, in reach)

        cmp     dl, 0
        jnz     check_norm
        cmp     si, 0
        jz      zero_result     ; three zeros - finishing normalize

check_norm:
        test    dl, 80h         ; check if normalized
        jz      do_norm

end_norm:
        rcl     dl, 1           ; restore IEEE 754 format
        rcr     al, 1
        rcr     dx, 1
        ret

zero_result:
        mov     dh, 0           ; zero to be returned as a result
        ret

;*----------------------------------------------------------------------------
; 32 bit floating point SUBTRACTION
; Parameter A - the number from which other operand is subtracted
; Parameter B - the number to subtract
;
; Return:       A = A - B
;
; Makes call to z8fpAdd to add B with inverse sign.
; FIX: z8fpAdd returns A when B is 0, not zero_result's 0
        align   2
add_ret:
        ret

z8fpSub:
        xor     bh, 80h         ; change sign of second operand
; Note: addition routine MUST follow.


;*----------------------------------------------------------------------------
; 32 bit floating point ADDITION
; Parameter A = addee 1
; Parameter B = addee 2
;
; Return: A = SUM = A+B
;
z8fpAdd:
        test    bh, 7FH         ; test zero
        jz      add_ret         ; FIX: was zero_result

; to intermediate format
        mov     al, 0           ; init temporary
        clc
        rcl     dx, 1
        rcl     al, 1           ; TEMP.1 = sign A
        stc
        rcr     dl, 1           ; for normal value MSB=1!
        clc
        rcl     bx, 1
        rcl     al, 1           ; TEMP.0 = sign B
        stc
        rcr     bl, 1           ; make MSB explicit
; (for normal value MSB=1!)
        cmp     dh, 0
        jz      add_swap        ; A=0, load B to A

        cmp     dh, bh
        jc      add_shift_A     ; AE<BE

add_swap:
        xchg    dx, bx          ; load A with lower value
        xchg    si, di
        rcr     al, 1           ; TEMP.0 = sign B, C = sign A
        jnc     add_shift_A
        or      al, 2           ; TEMP.1 = sign A

add_shift_A:

        cmp     bh, 0
        jnz     add_l1          ; A=0, no shift needed, return
        rcr     al, 1           ; make TEMP.0 = sign A
        jmp     end_norm        ; restore A format and return

add_l1:
; both AE and BE exponents are unsigned integers
; exception is 0 where either of them can be 0
        mov     cl, bh
        sub     cl, dh          ; cnt = number of shifts
; if difference within AE and BE is more than 24 (3 bytes shift)
; we make no addition returning greater number
        jz      add_oper

add_sh:
        clc                     ; FIX: shift, not rotate, through C
        rcr     dl, 1
        rcr     si, 1
        inc     dh
        dec     cl
        jnz     add_sh

add_oper:
        test    al, 1           ; test B sign, C=0
        jz      add_s2
        not     di
        not     bl
        stc                     ; to make B in inverse code
add_s2:
        rcr     bl, 1           ; shift to install the sign
        rcr     di, 1

        test    al, 2           ; test A sign, C=0
        jz      add_s1
        not     si
        not     dl
        stc                     ; to make A in inverse code
add_s1:
        rcr     dl, 1           ; shift to install the sign
        rcr     si, 1
        inc     dh              ; adjust A's exponent

; Two stages of addition:
; I. The Addition itself of inverse codes.
        add     si, di
        adc     dl, bl
; II. Finish the addition:
; 1) Add carry for cycling adder of inverse codes.
; 2) Rounding: since the lowest bit gets lost, use it now for rounding
; NOTE: in case when no overflow occurs must decrement the 1
        adc     si, 0
        adc     dl, 0
; Result adjust is only needed in case of overflow.
; Operand sign test, tests if signs are equal
        mov     ah, al
        ror     ah, 1           ; ATMP.0 = A sign
        xor     ah, al          ; xor TEMP.0 = B sign
        and     ah, 1           ; mask low bit,
; Z is equal to the result sign
        jnz     add_dsgn        ; different signs
; equal signs, overflow is possible
; Operand and result sign equality test
        mov     ah, dl
        rol     ah, 1           ; ATMP.0 = result sign
        and     ah, 1           ; mask low bit
        xor     ah, al          ; xor TEMP.0 = B sign
        jz      add_dsgn        ; result sign is equal to B's,
; no overflow
; sign of result is opposite to signs of operands, overflow adjust
        test    al, 1           ; test if sign is minus
                                ; assume plus, C=0
        jz      add_ovad        ; do adjust
        stc                     ; sign is minus
add_ovad:        ; overflow adjust:
        rcr     dl, 1           ; shift to install the proper sign
        rcr     si, 1           ; and escape overflow condition
        inc     dh              ; adjust A's exponent
add_dsgn:
        and     al, 0FEh        ; FIX: TEMP.0 = sign of a positive result

        test    dl, 80H         ; for inverse code
        jz      add_done
        not     si              ; negative must be inverted
        not     dl              ; again to direct code
        stc
        rcl     al, 1           ; save A sign to TEMP.0

add_done:
        jmp     do_norm         ; number is not normalized
; need to check for normalization here - give control to normalization routine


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
        align   2
z8fpMul:

        cmp     dh, 0
        jz      mul_zero        ; A = 0 = result of multiplication
        cmp     bh, 0
        jnz     mul_nonzero
mul_zero:
        jmp     zero_result     ; need to clear?
mul_nonzero:

        mov     al, 0           ; init temporary
; to intermediate format
        clc
        rcl     dx, 1
        rcl     al, 1           ; TEMP.1 = sign A
        stc
        rcr     dl, 1           ; for normal value MSB=1!
        clc
        rcl     bx, 1
        rcl     al, 1           ; TEMP.0 = sign B
        stc
        rcr     bl, 1           ; make MSB explicit (for normal value MSB=1!)

; determine result sign
        mov     ah, al          ; TEMP.0 = B sign
        ror     ah, 1           ; ATMP.0 = A sign
        xor     al, ah          ; TEMP.0 = S sign

; Algorithm scheme
; A S B
; 1. S = 0, CNT = 24
; 2. if B.0 then S += A
; 3. S (C)
; 4. B (C)
; 5. if --CNT 0 then 2
; 6. A = S

        mov     bp, 0
        mov     ch, 0

        mov     cl, 24
mul_cycle:
        test    di, 1           ; test operand 2, C=0
        jz      add_shift
        add     bp, si          ; add
        adc     ch, dl
add_shift:
        rcr     ch, 1           ; shift partial product
        rcr     bp, 1
        rcr     bl, 1
        rcr     di, 1
        dec     cl
        jnz     mul_cycle

; @comm
; Resulting exponent computation.
; both lay within 0 and 255
; Overflow is when by multiplication exponents are both large;
; underflow is when by multiplication exponents are both small.
; For normal operation following SUB and ADD must either
; have both carries set or no carries set.

        sub     dh, FP_BASE-2   ; subtract characteristic
        jc      mul_undercheck

        add     dh, bh          ; add exponents
        jc      z8fpOVR
        jmp     load_result

mul_undercheck:
        add     dh, bh          ; add exponents
        jnc     z8fpOVR         ; UNR

load_result:
        mov     dl, ch
        mov     si, bp

        test    dl, 80H         ; check if normalized
        stc                     ; straightforward rounding
        jz      to_norm_rounded ; trick for direct rounding
        jmp     end_norm
to_norm_rounded:
        jmp     do_norm_rounded

; overflow
z8fpOVR:
        stc
; restore the operand A or not?
        ret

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
        align   2
z8fpDiv:
        cmp     dh, 0
        jnz     div_nonzero
        jmp     zero_result
div_nonzero:
        cmp     bh, 0
        jz      z8fpOVR

; to intermediate format
        mov     al, 0           ; init temporary
        clc
        rcl     dx, 1
        rcl     al, 1           ; TEMP.1 = sign A
        stc
        rcr     dl, 1           ; for normal value MSB=1!
        clc
        rcl     bx, 1
        rcl     al, 1           ; TEMP.0 = sign B
        stc
        rcr     bl, 1           ; make MSB explicit
; (for normal value MSB=1!)
; determine result sign
        mov     ah, al          ; TEMP.0 = B sign
        ror     ah, 1           ; ATMP.0 = A sign
        xor     al, ah          ; TEMP.0 = S sign

; S = A/B               algorithm

; 1) A=dividend, S=0, B=divisor, CNT=24
; 2) 1<<<A
; 3) S = S - B
; 4) if S <-0; S=S+B else Q<-1
; 5) if CNT0 then 2
; result is left aligned in A
        mov     ch, 0
        mov     bp, 0
        mov     cl, 24

; rcf
; rlc ATMP ; prepare extra borrow bit
div_cycle:
        sub     si, di          ; subtract
        sbb     dl, bl
        cmc                     ; result bit = !C

; If there was carry, that is borrow, we need to write 0
; to result and to restore the dividend (A).
; However if a significant bit was shifted out, we need
; to adjust the result.
        jc      div_shift       ; write if 1
        test    ah, 1           ; check last borrow state
        stc
        jnz     div_shift
        add     si, di          ; restore
        adc     dl, bl
        clc                     ; value = 0

div_shift:
        rcl     bp, 1           ; shift the result bit into result
        rcl     ch, 1

        rcl     si, 1           ; shift dividend
        rcl     dl, 1
        rcl     ah, 1           ; save carry if any

        dec     cl
        jnz     div_cycle
; Resulting exponent computation. Both lay within 0 and 255.
; Overflow is when by division divisor exponent (EB) is small
; and dividend exponent (EA) is large EB >> EA;
; underflow is when by division divisor exponent (EB) is large
; and dividend exponent (EA) is small: EB EA.
; For normal operation following SUB and ADD must either
; have both carries set or no carries set.
        sub     dh, FP_BASE+1
        jc      div_undercheck

        sub     dh, bh          ; subtract exponents
        jnc     z8fpOVR         ; no borrow indicates underflow
        jmp     load_result

div_undercheck:
        sub     dh, bh          ; subtract exponents
        jc      z8fpOVR         ; borrow indicates underflow

        mov     dl, ch          ; load_result
        mov     si, bp

        test    dl, 80H         ; check if normalized
        stc                     ; straightforward rounding
        jz      to_norm_rounded ; trick for direct rounding
        jmp     end_norm
