;;; -*- mode: asm; mode: flyspell-prog; -*-

;;; Our own fast floating point, continued from ffp.inc: FDIV, the
;;; conversions, and the rare ends of the routines there.

;;; The largest number of R0H's sign
ffp_clamp:
        or.b    #$7F, r0h
        mov.b   #$7F, r0l
        mov.w   #$FFFF, r1
        rts
ffp_zero:
        sub.w   r0, r0
        sub.w   r1, r1
        rts

;;; FMUL's product has the exponent R0H+1, or R0H+2, and the sign in R2H:
;;; 254 or 255 at R0H=253, which may be too large, and 0 or 1 at 255,
;;; which may be zero. Make it with 101 or 102 instead and look.
fmul_edge:
        cmp.b   #253, r0h
        beq     fmul_edge_254
fmul_edge_clamp:
        mov.b   r2h, r0h
        bra     ffp_clamp
fmul_edge_254:
        mov.b   #100, r0h
        jsr     @fmul_product
        btst    #7, r0l
        beq     ffp_clamp       ; 255
        mov.w   #(254-101)<<7, r4
        add.w   r4, r0
        rts
fmul_edge_low:
        cmp.b   #$FF, r0h
        bne     ffp_zero
        mov.b   #100, r0h
        jsr     @fmul_product
        btst    #7, r0l
        bne     ffp_zero        ; 0
        mov.w   #101<<7, r4
        sub.w   r4, r0
        rts

;;; FCMP when B is negative, zero or has the exponent 1: compare both as
;;; longs in order, zero or a negative's magnitude negated
fcmp_keys:
        push    r0
        push    r1
        push    r2
        push    r3
        bsr     fcmp_key
        push    r0
        push    r1
        mov.w   r2, r0
        mov.w   r3, r1
        bsr     fcmp_key        ; R0:R1=B's
        pop     r3
        pop     r2              ; R2:R3=A's
        cmp.w   r0, r2
        bgt     fcmp_keys_greater
        blt     fcmp_keys_less
        cmp.w   r1, r3
        bhi     fcmp_keys_greater
        blo     fcmp_keys_less
        bsr     fcmp_restore
        andc    #~(CCR_N|CCR_V)&$FF, ccr
        orc     #CCR_Z, ccr
        bra     fcmp_keys_return
fcmp_keys_greater:
        bsr     fcmp_restore
        andc    #~(CCR_N|CCR_Z|CCR_V)&$FF, ccr
        bra     fcmp_keys_return
fcmp_keys_less:
        bsr     fcmp_restore
        andc    #~(CCR_Z|CCR_V)&$FF, ccr
        orc     #CCR_N, ccr
fcmp_keys_return:
        adds    #2, sp          ; no flags change
        adds    #2, sp
        adds    #2, sp
        adds    #2, sp
        rts
;;; R0-R3 from below the return address
fcmp_restore:
        mov.w   @(8, sp), r0
        mov.w   @(6, sp), r1
        mov.w   @(4, sp), r2
        mov.w   @(2, sp), r3
        rts
;;; R0:R1=the long R0:R1 compares as
fcmp_key:
        mov.b   r0h, r0h
        bmi     fcmp_key_negative
        bne     fcmp_key_return
        btst    #7, r0l
        bne     fcmp_key_return
fcmp_key_zero:
        sub.w   r0, r0          ; the exponent is 0
        sub.w   r1, r1
fcmp_key_return:
        rts
fcmp_key_negative:
        bclr    #7, r0h
        mov.b   r0h, r0h
        bne     fcmp_key_negate
        btst    #7, r0l
        beq     fcmp_key_zero
fcmp_key_negate:
        jmp     @neg_long

;;; FDIV: R0:R1=R0:R1/R2:R3; a zero B gives the largest number of the
;;; sign. The 24-bit quotient of the mantissas, A's shifted up 23, one
;;; bit a step.
ffp_fdiv:
        mov.b   r0h, r6h
        xor.b   r2h, r6h        ; R6H=the sign
        mov.w   r2, r5
        add.w   r5, r5          ; R5H=B's exponent
        mov.b   r5h, r5h
        bne     fdiv_nonzero
fdiv_clamp:
        mov.b   r6h, r0h
        jmp     @ffp_clamp
fdiv_zero:
        jmp     @ffp_zero
fdiv_nonzero:
        mov.w   r0, r4
        add.w   r4, r4          ; R4H=A's exponent
        mov.b   r4h, r4h
        beq     fdiv_zero
        mov.b   r4h, r4l
        mov.b   #0, r4h
        add.b   #127, r4l
        addx.b  #0, r4h
        sub.b   r5h, r4l
        subx.b  #0, r4h         ; R4=exponent if A's mantissa>=B's
        bset    #7, r0l
        mov.b   #0, r0h         ; R0:R1=A's mantissa
        bset    #7, r2l
        mov.b   #0, r2h         ; R2:R3=B's mantissa
        cmp.w   r2, r0
        bhi     fdiv_divide
        blo     fdiv_shift
        cmp.w   r3, r1
        bhs     fdiv_divide
fdiv_shift:
        add.w   r1, r1
        rotxl.b r0l
        rotxl.b r0h
        subs    #1, r4
fdiv_divide:
        mov.b   r4h, r4h
        bmi     fdiv_zero        ; underflow
        bne     fdiv_clamp
        mov.b   r4l, r4l
        beq     fdiv_zero
        cmp.b   #255, r4l
        beq     fdiv_clamp
        push    r4              ; the exponent
        push    r6              ; the sign
        mov.b   #24, r4h        ; the bits to make
        mov.b   #0, r4l
        sub.w   r5, r5          ; R4L:R5=quotient
fdiv_bit:
        add.w   r5, r5
        rotxl.b r4l
        sub.w   r3, r1
        subx.b  r2l, r0l
        subx.b  r2h, r0h
        bcc     fdiv_one
        add.w   r3, r1          ; too much: back
        addx.b  r2l, r0l
        addx.b  r2h, r0h
        bra     fdiv_next
fdiv_one:
        bset    #0, r5l
fdiv_next:
        add.w   r1, r1
        rotxl.b r0l
        rotxl.b r0h
        dec.b   r4h
        bne     fdiv_bit
        pop     r6
        mov.b   r4l, r0l
        mov.w   r5, r1          ; R0L:R1=quotient
        mov.b   r6h, r0h
        pop     r4
        mov.b   r4l, r4h
        bra     ffp_pack
;;; Pack the sign in R0H, the exponent R4H and the mantissa R0L:R1
ffp_pack:
        shll.b  r0l             ; the hidden bit off
        shll.b  r0h
        rotxr.b r4h
        rotxr.b r0l
        mov.b   r4h, r0h
        rts

;;; FLTI: R0:R1=float(R1)
ffp_flti:
        mov.b   r1h, r0h        ; the sign
        bpl     flti_positive
        not.b   r1h
        neg.b   r1l
        bne     flti_positive
        inc.b   r1h
flti_positive:
        mov.b   r1h, r0l
        mov.b   r1l, r1h
        mov.b   #0, r1l         ; R0L:R1=|R1|<<8
        mov.b   #126+16, r4h    ; the exponent if its top bit is set
        mov.b   r0l, r0l
        bmi     ffp_pack
        bne     flt_bit
        mov.b   r1h, r0l        ; a byte up
        beq     flt_zero
        mov.b   #0, r1h
        add.b   #-8&$FF, r4h
        mov.b   r0l, r0l
        bmi     ffp_pack
flt_bit:
        dec.b   r4h
        add.w   r1, r1
        rotxl.b r0l
        bpl     flt_bit
        bra     ffp_pack
flt_zero:
        jmp     @ffp_zero

;;; FLTL: R0:R1=float(R0:R1), truncated
ffp_fltl:
        mov.b   r0h, r5h        ; the sign
        bpl     fltl_positive
        bsr     neg_long
fltl_positive:
        mov.b   #126+32, r4h
        mov.b   #4, r4l
fltl_byte:
        mov.b   r0h, r0h
        bne     fltl_bit
        mov.b   r0l, r0h        ; a byte up
        mov.b   r1h, r0l
        mov.b   r1l, r1h
        mov.b   #0, r1l
        add.b   #-8&$FF, r4h
        dec.b   r4l
        bne     fltl_byte
        bra     flt_zero
fltl_bit:
        bmi     fltl_pack
        dec.b   r4h
        add.w   r1, r1
        rotxl.b r0l
        rotxl.b r0h
        bra     fltl_bit
fltl_pack:
        mov.b   r1h, r1l        ; the top 24 bits
        mov.b   r0l, r1h
        mov.b   r0h, r0l
        mov.b   r5h, r0h
        bra     ffp_pack

;;; R0:R1=-R0:R1
neg_long:
        not.b   r0h
        not.b   r0l
        not.b   r1h
        neg.b   r1l
        bne     neg_long_return
        add.b   #1, r1h
        addx.b  #0, r0l
        addx.b  #0, r0h
neg_long_return:
        rts

;;; FIXI: R1=int(R0:R1), R0 its sign extension; truncated toward zero;
;;; out of range gives H'7FFF or -H'8000
ffp_fixi:
        mov.w   r0, r4
        add.w   r4, r4          ; R4H=exponent
        mov.b   #126+16, r4l
        sub.b   r4h, r4l        ; R4L=the shift down
        bls     fixi_clamp
        cmp.b   #16, r4l
        bhs     flt_zero    ; below 1
        mov.b   r0h, r5h        ; the sign
        mov.b   r1h, r1l
        mov.b   r0l, r1h
        bset    #7, r1h         ; R1=the mantissa's top 16 bits
fixi_bit:
        shlr.b  r1h
        rotxr.b r1l
        dec.b   r4l
        bne     fixi_bit
        sub.w   r0, r0
        mov.b   r5h, r5h
        bpl     fixi_return
        bra     neg_long
fixi_return:
        rts
fixi_clamp:
        mov.b   r0h, r0h
        bmi     fixi_negative
        sub.w   r0, r0
        mov.w   #$7FFF, r1
        rts
fixi_negative:
        mov.w   #$FFFF, r0
        mov.w   #$8000, r1
        rts

;;; FIXL: R0:R1=int(R0:R1), truncated toward zero; out of range gives
;;; H'7FFFFFFF or H'80000000
ffp_fixl:
        mov.w   r0, r4
        add.w   r4, r4          ; R4H=exponent
        mov.b   #126+32, r4l
        sub.b   r4h, r4l        ; R4L=the shift down
        bls     fixl_clamp
        cmp.b   #32, r4l
        blo     fixl_shift
        sub.w   r0, r0          ; below 1
        sub.w   r1, r1
        rts
fixl_shift:
        mov.b   r0h, r5h        ; the sign
        mov.b   r0l, r0h
        bset    #7, r0h
        mov.b   r1h, r0l
        mov.b   r1l, r1h
        mov.b   #0, r1l         ; R0:R1=mantissa from bit 31
fixl_bit:
        shlr.b  r0h
        rotxr.b r0l
        rotxr.b r1h
        rotxr.b r1l
        dec.b   r4l
        bne     fixl_bit
        mov.b   r5h, r5h
        bmi     neg_long
        rts
fixl_clamp:
        mov.b   r0h, r0h
        bmi     fixl_negative
        mov.w   #$7FFF, r0
        mov.w   #$FFFF, r1
        rts
fixl_negative:
        mov.w   #$8000, r0
        sub.w   r1, r1
        rts

;;; Local Variables:
;;; mode: asm
;;; End:
;;; vim: set ft=asm et ts=4 sw=4:
