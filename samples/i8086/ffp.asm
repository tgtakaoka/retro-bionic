;;; -*- mode: asm; mode: flyspell-prog; -*-
        cpu     8086

;;; Our own fast floating point, in the spirit of MC68343 FFP: single
;;; precision in the IEEE layout, but no rounding (mantissas truncate),
;;; no NaN, infinity or denormals (a biased exponent of 0 is zero) and
;;; no flags. A zero result is +0, overflow clamps to the largest float
;;; of the sign (7F7FFFFFH), so no result has exponent FFH and no
;;; operand should, and underflow gives +0. FMUL drops the low by low
;;; partial product.
;;;
;;; Firmware at 3000H, entered through a jump table in ffp_entry.inc's
;;; order, 4 bytes a slot so that each starts at an even address. The
;;; fmandel_ffp cast loads it from the SD card as i8086/ffp.hex.
;;;
;;; A and the result are in DX:AX, B in CX:BX, a float's high word in
;;; DX or CX. Each entry may change AX, BX, CX and DX, keeps SI, DI, BP
;;; and the segment registers, and FCMP keeps every register.

        org     3000H
        jmp     fadd
        align   4
        jmp     fsub
        align   4
        jmp     fmul
        align   4
        jmp     fdiv
        align   4
        jmp     fcmp
        align   4
        jmp     flti
        align   4
        jmp     fltl
        align   4
        jmp     fixi
        align   4
        jmp     fixl

;;; FADD's alignment of B by 8 bits or more, out of its way
fadd_align16:
        cmp     si, 24*80H
        jae     fadd_align24
        mov     ch, bh          ; B>>16
        mov     bl, cl
        mov     bh, 0
        mov     cl, 0
        jmp     fadd_align_bits
fadd_align24:
        mov     ch, cl          ; B>>24
        xor     bx, bx
        mov     cl, 0
        jmp     fadd_aligned
fadd_align8:
        cmp     si, 16*80H
        jae     fadd_align16
        mov     ch, bl          ; B>>8
        mov     bl, bh
        mov     bh, cl
        mov     cl, 0
        jmp     fadd_align_bits

;;; A=A-B
        align   2
fsub:
        xor     ch, 80H         ; negate B
        nop                     ; fadd at an even address
;;; A=A+B
;;; Mantissas add as 32 bits, A's in DL:AX:DH and B's in CL:BX:CH, the
;;; low bytes guards for what B loses to its alignment.
fadd:
        push    si
        push    di
        mov     si, dx
        and     si, 7FFFH       ; |A| high word
        mov     di, cx
        and     di, 7FFFH       ; |B| high word
        cmp     si, di
        jne     fadd_order
        cmp     ax, bx
fadd_order:
        jae     fadd_ordered
        xchg    ax, bx          ; so that |A|>=|B|
        xchg    dx, cx
        xchg    si, di
fadd_ordered:
        cmp     di, 80H
        jae     fadd_b
        cmp     si, 80H         ; B's exponent is 0
        jae     fadd_return     ; A
        xor     ax, ax          ; A's too: +0
        xor     dx, dx
fadd_return:
        pop     di
        pop     si
        ret
fadd_b:
        and     si, 7F80H
        and     di, 7F80H
        sub     si, di          ; SI=exponent difference*80H
        cmp     si, 25*80H
        jae     fadd_return     ; B is lost: A
        mov     di, dx
        and     di, 0FF80H      ; DI=sign and exponent of the result
        xor     dh, ch          ; DH bit 7: subtract
        or      dl, 80H         ; hidden bits
        or      cl, 80H
        cmp     si, 8*80H
        jae     fadd_align8
        mov     ch, 0           ; B's guard
        or      si, si
        jz      fadd_aligned
fadd_align_bits:
        test    si, 4*80H
        jz      fadd_align2
        shr     cl, 1
        rcr     bx, 1
        rcr     ch, 1
        shr     cl, 1
        rcr     bx, 1
        rcr     ch, 1
        shr     cl, 1
        rcr     bx, 1
        rcr     ch, 1
        shr     cl, 1
        rcr     bx, 1
        rcr     ch, 1
fadd_align2:
        test    si, 2*80H
        jz      fadd_align1
        shr     cl, 1
        rcr     bx, 1
        rcr     ch, 1
        shr     cl, 1
        rcr     bx, 1
        rcr     ch, 1
fadd_align1:
        test    si, 1*80H
        jz      fadd_aligned
        shr     cl, 1
        rcr     bx, 1
        rcr     ch, 1
fadd_aligned:
        test    dh, dh
        mov     dh, 0           ; A's guard
        js      fadd_sub
        add     dh, ch
        adc     ax, bx
        adc     dl, cl
        jnc     fadd_pack
        rcr     dl, 1           ; carry out: one place right
        rcr     ax, 1
        add     di, 80H
        mov     bx, di
        or      bx, 807FH
        inc     bx
        jnz     fadd_pack
        jmp     fadd_clamp      ; exponent FFH
fadd_sub:
        sub     dh, ch
        sbb     ax, bx
        sbb     dl, cl
        js      fadd_pack       ; normalized
        xor     si, si          ; SI=left shifts*80H
        test    dl, dl
        jnz     fadd_norm_bits
fadd_norm_byte:
        mov     cl, dh
        or      cl, al
        or      cl, ah
        jz      fadd_zero       ; A=B
        mov     dl, ah
        mov     ah, al
        mov     al, dh
        mov     dh, 0
        add     si, 8*80H
        test    dl, dl
        jz      fadd_norm_byte
        js      fadd_norm_done
fadd_norm_bits:
        shl     dh, 1
        rcl     ax, 1
        rcl     dl, 1
        add     si, 80H
        test    dl, dl
        jns     fadd_norm_bits
fadd_norm_done:
        mov     cx, di
        and     cx, 7F80H
        cmp     cx, si
        jbe     fadd_zero       ; underflow
        sub     di, si
fadd_pack:
        and     dl, 7FH
        mov     dh, 0
        or      dx, di
fadd_exit:
        pop     di
        pop     si
        ret
fadd_zero:
        xor     ax, ax
        xor     dx, dx
        jmp     fadd_exit
fadd_clamp:
        mov     dx, di
        and     dx, 8000H
        or      dx, 7F7FH
        mov     ax, 0FFFFH
        jmp     fadd_exit

;;; FMUL's zero result, before it to be in reach
fmul_zero:
        xor     ax, ax
        xor     dx, dx
        jmp     fmul_exit

;;; A=A*B
;;; With A's mantissa A1:A0, A1 16 bits and A0 8, and B's B1:B0, the
;;; product is A1*B1+(A1*B0+A0*B1)/2^16, three MULs, or two for a
;;; square.
        align   2
fmul:
        push    si
        push    di
        mov     si, dx
        and     si, 7F80H
        jz      fmul_zero
        mov     di, cx
        and     di, 7F80H
        jz      fmul_zero
        add     di, si          ; DI=sum of exponents*80H
        xor     dh, ch
        shl     dh, 1
        adc     di, 0           ; DI bit 0: sign
        or      dl, 80H
        mov     dh, dl
        mov     dl, ah
        mov     si, dx          ; SI=A1
        mov     ah, al
        mov     al, 0           ; AX=A0*2^8
        or      cl, 80H
        mov     ch, cl
        mov     cl, bh          ; CX=B1
        mov     bh, bl
        mov     bl, 0           ; BX=B0*2^8
        cmp     si, cx
        jne     fmul_mul3
        cmp     ax, bx
        je      fmul_square
fmul_mul3:
        mul     cx
        mov     ax, bx
        mov     bx, dx          ; A0*B1/2^16
        mul     si
        add     bx, dx          ; +A1*B0/2^16
        mov     ax, si
        sbb     si, si          ; SI=-carry
        mul     cx
        add     ax, bx
        adc     dx, 0
        sub     dx, si          ; DX:AX=product
fmul_product:
        js      fmul_normal
        shl     ax, 1
        rcl     dx, 1
        sub     di, 80H
fmul_normal:
        cmp     di, 127*80H
        jb      fmul_zero       ; exponent<=0
        cmp     di, 381*80H
        jae     fmul_clamp      ; exponent>=FFH
        sub     di, 126*80H     ; DI=exponent*80H, bit 0 sign
        mov     al, ah
        mov     ah, dl
        mov     dl, dh
        and     dl, 7FH
        mov     dh, 0
        ror     di, 1           ; sign to bit 15, exponent*40H
        mov     bx, di
        and     bx, 7FFFH
        add     di, bx
        or      dx, di
fmul_exit:
        pop     di
        pop     si
        ret
fmul_clamp:
        ror     di, 1
        and     di, 8000H
        mov     dx, 7F7FH
        or      dx, di
        mov     ax, 0FFFFH
        jmp     fmul_exit
fmul_square:                    ; the same mantissas: A1*A1+2*A1*A0/2^16
        mul     si
        mov     bx, dx
        mov     ax, si
        mul     si
        add     ax, bx
        adc     dx, 0
        add     ax, bx
        adc     dx, 0
        jmp     fmul_product

;;; A=A/B; B=0 clamps, then A=0 gives 0
;;; Restoring division of the 24-bit mantissas, a sentinel bit in the
;;; quotient counting the 24 steps.
        align   2
fdiv:
        push    si
        push    di
        push    bp
        mov     si, dx
        xor     si, cx
        push    si              ; sign
        mov     di, cx
        and     di, 7F80H
        jz      fdiv_clamp      ; B=0
        mov     bp, dx
        and     bp, 7F80H
        jz      fdiv_zero       ; A=0
        sub     bp, di          ; BP=exponent difference*80H
        and     dx, 7FH
        or      dl, 80H         ; DX:AX=A's mantissa
        and     cx, 7FH
        or      cl, 80H         ; CX:BX=B's
        cmp     dx, cx
        jne     fdiv_order
        cmp     ax, bx
fdiv_order:
        jae     fdiv_start
        shl     ax, 1
        rcl     dx, 1
        sub     bp, 80H
fdiv_start:
        xor     si, si
        mov     di, 1           ; sentinel
fdiv_loop:
        cmp     dx, cx
        jne     fdiv_cmp
        cmp     ax, bx
fdiv_cmp:
        jb      fdiv_bit        ; CF=0 for the quotient bit... inverted
        sub     ax, bx
        sbb     dx, cx
        stc
        jmp     fdiv_shift
fdiv_bit:
        clc
fdiv_shift:
        rcl     di, 1
        rcl     si, 1
        shl     ax, 1
        rcl     dx, 1
        test    si, 100H
        jz      fdiv_loop
        cmp     bp, -127*80H
        jle     fdiv_zero       ; exponent<=0
        cmp     bp, 128*80H
        jge     fdiv_clamp      ; exponent>=FFH
        add     bp, 127*80H
        mov     dx, si
        and     dx, 7FH
        or      dx, bp
        mov     ax, di
        pop     si
        and     si, 8000H
        or      dx, si
        jmp     fdiv_exit
fdiv_zero:
        pop     si
        xor     ax, ax
        xor     dx, dx
        jmp     fdiv_exit
fdiv_clamp:
        pop     si
        and     si, 8000H
        mov     dx, 7F7FH
        or      dx, si
        mov     ax, 0FFFFH
fdiv_exit:
        pop     bp
        pop     di
        pop     si
        ret

;;; Compare A with B, the flags set as by a signed integer compare of A
;;; with B; any float of exponent 0 is zero.
        align   2
fcmp:
        push    si
        push    di
        xor     si, si          ; SI=A's high word as a signed key
        test    dx, 7F80H
        jz      fcmp_a
        mov     si, dx
        or      si, si
        jns     fcmp_a
        xor     si, 7FFFH
fcmp_a:
        xor     di, di          ; DI=B's
        test    cx, 7F80H
        jz      fcmp_b
        mov     di, cx
        or      di, di
        jns     fcmp_b
        xor     di, 7FFFH
fcmp_b:
        cmp     si, di
        jne     fcmp_exit
        or      si, si          ; the same sign, both zero or not
        jz      fcmp_exit
        mov     si, ax
        mov     di, bx
        js      fcmp_neg
        xor     si, 8000H       ; unsigned low words as signed
        xor     di, 8000H
        cmp     si, di
        jmp     fcmp_exit
fcmp_neg:
        xor     si, 7FFFH       ; and reversed
        xor     di, 7FFFH
        cmp     si, di
fcmp_exit:
        pop     di
        pop     si
        ret

;;; A=float(AX)
        align   2
flti:
        xor     dx, dx
        or      ax, ax
        jz      flti_exit       ; +0
        mov     cx, 142*80H     ; sign and exponent of AX*2^-16
        jns     flti_pos
        neg     ax
        mov     cx, 8000H+142*80H
flti_pos:
        or      ah, ah
        jnz     flti_bits
        mov     ah, al
        mov     al, 0
        sub     cx, 8*80H
flti_bits:
        or      ax, ax
        js      flti_pack
flti_loop:
        sub     cx, 80H
        shl     ax, 1
        jns     flti_loop
flti_pack:
        mov     dl, ah
        and     dl, 7FH
        or      dx, cx
        mov     ah, al
        mov     al, 0
flti_exit:
        ret

;;; A=float(DX:AX)
        align   2
fltl:
        mov     cx, 158*80H     ; sign and exponent of DX:AX*2^-32
        or      dx, dx
        jns     fltl_pos
        neg     dx
        neg     ax
        sbb     dx, 0
        mov     cx, 8000H+158*80H
fltl_pos:
        or      dx, dx
        jnz     fltl_byte
        or      ax, ax
        jz      fltl_exit       ; +0
        mov     dx, ax
        xor     ax, ax
        sub     cx, 16*80H
fltl_byte:
        or      dh, dh
        jnz     fltl_bits
        mov     dh, dl
        mov     dl, ah
        mov     ah, al
        mov     al, 0
        sub     cx, 8*80H
fltl_bits:
        or      dx, dx
        js      fltl_pack
fltl_loop:
        sub     cx, 80H
        shl     ax, 1
        rcl     dx, 1
        test    dx, dx
        jns     fltl_loop
fltl_pack:
        mov     al, ah
        mov     ah, dl
        mov     dl, dh
        and     dl, 7FH
        mov     dh, 0
        or      dx, cx
fltl_exit:
        ret

;;; AX=int(A), truncated toward zero, clamped
        align   2
fixi:
        mov     cx, dx
        shl     cx, 1           ; CH=exponent
        sbb     bx, bx          ; BX=-sign
        cmp     ch, 127
        jb      fixi_zero       ; |A|<1
        cmp     ch, 142
        jae     fixi_clamp
        mov     cl, 142
        sub     cl, ch          ; 1 to 15
        or      dl, 80H
        mov     dh, dl
        mov     dl, ah
        mov     ax, dx
        shr     ax, cl
        xor     ax, bx
        sub     ax, bx
        ret
fixi_zero:
        xor     ax, ax
        ret
fixi_clamp:
        mov     ax, 7FFFH
        sub     ax, bx
        ret

;;; DX:AX=int(A), truncated toward zero, clamped
        align   2
fixl:
        mov     cx, dx
        shl     cx, 1           ; CH=exponent
        sbb     bx, bx          ; BX=-sign
        cmp     ch, 127
        jb      fixl_zero       ; |A|<1
        cmp     ch, 158
        jae     fixl_clamp
        mov     cl, 158
        sub     cl, ch          ; 1 to 31
        mov     ch, 0
        or      dl, 80H
        mov     dh, dl
        mov     dl, ah
        mov     ah, al
        mov     al, 0           ; DX:AX=mantissa*2^8
        cmp     cl, 16
        jb      fixl_bits
        mov     ax, dx
        xor     dx, dx
        sub     cl, 16
        shr     ax, cl
        jmp     fixl_sign
fixl_bits:
        shr     dx, 1
        rcr     ax, 1
        loop    fixl_bits
fixl_sign:
        xor     ax, bx
        xor     dx, bx
        sub     ax, bx
        sbb     dx, bx
        ret
fixl_zero:
        xor     ax, ax
        xor     dx, dx
        ret
fixl_clamp:
        mov     ax, 0FFFFH
        mov     dx, 7FFFH
        sub     ax, bx
        sbb     dx, bx
        ret

        end
