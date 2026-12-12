;;; -*- mode: asm; mode: flyspell-prog; -*-

;;; FDIV, FCMP and the conversions of our own fast floating point, and
;;; the returns FADD and FMUL share, in Z80 code for all the builds;
;;; see ffp.inc.

;;; +0
ffp_zero:
        ld      HL, 0
        ld      D, H
        ld      E, L
        ret

;;; The largest float of the sign in B bit 7
ffp_clamp:
        ld      A, B
        or      7FH
        ld      D, A
        ld      E, 7FH
        ld      HL, 0FFFFH
        ret

;;; Pack the sign in B bit 7, the exponent in A (1 to 254) and the
;;; mantissa in D:E:H, its hidden bit set, into DE:HL
ffp_pack:
        ld      C, A
        ld      L, H
        ld      H, E
        ld      A, D
        add     A, A            ; drop the hidden bit
        srl     C               ; F.C=exponent's low bit
        rra
        ld      E, A
        ld      A, B
        and     80H
        or      C
        ld      D, A
        ret

        align   2
;;; A=A/B; B=0 clamps, then A=0 gives 0
;;; Restoring division of the 24-bit mantissas, A's in A:HL, B's in
;;; C:DE, the quotient shifting into B:IY behind a sentinel bit.
ffp_fdiv:
        ld      A, (IX+2)
        add     A, A
        ld      A, (IX+3)
        adc     A, A            ; B's exponent
        ld      C, A
        ld      A, D
        xor     (IX+3)
        ld      B, A            ; B bit 7: the quotient's sign
        inc     C
        dec     C
        jp      Z, ffp_clamp    ; B=0
        ld      A, E
        add     A, A
        ld      A, D
        adc     A, A            ; A's exponent
        jp      Z, ffp_zero     ; A=0
        push    IY
        push    BC              ; sign
        sub     C
        ld      C, A
        sbc     A, A
        ld      B, A            ; BC=exponent difference
        ld      A, C
        add     A, 127
        ld      C, A
        ld      A, B
        adc     A, 0
        ld      B, A
        push    BC              ; quotient's exponent
        ld      A, E
        or      80H             ; A:HL=A's mantissa
        ld      C, (IX+2)
        set     7, C
        ld      D, (IX+1)
        ld      E, (IX+0)       ; C:DE=B's
        cp      C
        jr      NZ, fdiv_order
        or      A
        sbc     HL, DE
        add     HL, DE          ; F.C=HL<DE
fdiv_order:
        jr      NC, fdiv_start
        pop     IY
        dec     IY              ; one less exponent
        push    IY
        add     HL, HL          ; A's mantissa one place left, F.C its bit 24
        rla
fdiv_start:
        ld      B, 0
        ld      IY, 1           ; sentinel
fdiv_loop:
        jr      C, fdiv_over    ; 25 bits: above B's mantissa
        sbc     HL, DE
        sbc     A, C
        jr      NC, fdiv_one
        add     HL, DE          ; restore
        adc     A, C
        add     IY, IY          ; quotient bit 0
        rl      B
        jr      fdiv_next
fdiv_over:
        or      A
        sbc     HL, DE
        sbc     A, C
fdiv_one:
        add     IY, IY          ; quotient bit 1
        rl      B
        inc     IY
fdiv_next:
        jr      C, fdiv_done    ; the sentinel out: 24 bits
        add     HL, HL
        rla
        jr      fdiv_loop
fdiv_done:
        push    IY
        pop     HL
        ld      D, B
        ld      E, H
        ld      H, L            ; D:E:H=quotient
        pop     BC              ; exponent
        ld      A, B
        or      A
        jr      NZ, fdiv_range
        ld      A, C
        pop     BC              ; sign
        pop     IY
        or      A
        jp      Z, ffp_zero     ; underflow
        cp      0FFH
        jp      NZ, ffp_pack
        jp      ffp_clamp
fdiv_range:
        pop     BC
        pop     IY
        jp      M, ffp_zero     ; underflow
        jp      ffp_clamp

        align   2
;;; Compare A with B: F.Z=1 if A=B, F.C=1 if A<B; any float of exponent
;;; 0 is zero.
ffp_fcmp:
        push    BC
        ld      B, A
        ld      A, E
        add     A, A
        ld      A, D
        adc     A, A
        ld      C, A            ; A's exponent
        ld      A, (IX+2)
        add     A, A
        ld      A, (IX+3)
        adc     A, A            ; B's exponent
        jr      Z, fcmp_b_zero
        inc     C
        dec     C
        jr      Z, fcmp_a_zero
        ld      A, D
        xor     (IX+3)
        jp      M, fcmp_signs   ; the signs differ
        bit     7, D
        jr      NZ, fcmp_negative
        ld      A, D
        cp      (IX+3)
        jr      NZ, fcmp_exit
        ld      A, E
        cp      (IX+2)
        jr      NZ, fcmp_exit
        ld      A, H
        cp      (IX+1)
        jr      NZ, fcmp_exit
        ld      A, L
        cp      (IX+0)
fcmp_exit:
        ld      A, B
        pop     BC
        ret
fcmp_negative:                  ; the larger magnitude is the less
        ld      A, (IX+3)
        cp      D
        jr      NZ, fcmp_exit
        ld      A, (IX+2)
        cp      E
        jr      NZ, fcmp_exit
        ld      A, (IX+1)
        cp      H
        jr      NZ, fcmp_exit
        ld      A, (IX+0)
        cp      L
        jr      fcmp_exit
fcmp_b_zero:                    ; A with 0
        inc     C
        dec     C
        jr      Z, fcmp_equal
fcmp_signs:                     ; A<B if A is negative
        bit     7, D
        jr      Z, fcmp_greater
fcmp_less:
        xor     A
        sub     1               ; F.C=1, F.Z=0
        jr      fcmp_exit
fcmp_a_zero:                    ; 0 with B
        bit     7, (IX+3)
        jr      Z, fcmp_less
fcmp_greater:
        ld      A, 1
        or      A               ; F.C=0, F.Z=0
        jr      fcmp_exit
fcmp_equal:
        xor     A               ; F.C=0, F.Z=1
        jr      fcmp_exit

        align   2
;;; A=float(HL)
ffp_flti:
        ld      A, H
        or      L
        jr      Z, flt_zero
        ld      B, H            ; sign
        bit     7, H
        jr      Z, flti_plus
        xor     A
        sub     L
        ld      L, A
        sbc     A, A
        sub     H
        ld      H, A            ; HL=-HL
flti_plus:
        ld      A, 142          ; exponent of HL*2^-16
        inc     H
        dec     H
        jr      NZ, flti_bits
        ld      H, L
        ld      L, 0
        ld      A, 134
flti_bits:
        bit     7, H
        jr      NZ, flti_pack
        add     HL, HL
        dec     A
        jr      flti_bits
flti_pack:
        ld      D, H
        ld      E, L
        ld      H, 0
        jp      ffp_pack
flt_zero:
        ld      D, A
        ld      E, A
        ret

        align   2
;;; A=float(DE:HL)
ffp_fltl:
        ld      A, D
        or      E
        or      H
        or      L
        jr      Z, flt_zero
        ld      B, D            ; sign
        bit     7, D
        jr      Z, fltl_plus
        call    neg32
fltl_plus:
        ld      A, 158          ; exponent of DE:HL*2^-32
fltl_bytes:
        inc     D
        dec     D
        jr      NZ, fltl_bits
        ld      D, E
        ld      E, H
        ld      H, L
        ld      L, 0
        sub     8
        jr      fltl_bytes
fltl_bits:
        bit     7, D
        jp      NZ, ffp_pack    ; L truncates
        add     HL, HL
        rl      E
        rl      D
        dec     A
        jr      fltl_bits

        align   2
;;; DE:HL=-DE:HL
neg32:
        xor     A
        sub     L
        ld      L, A
        ld      A, 0
        sbc     A, H
        ld      H, A
        ld      A, 0
        sbc     A, E
        ld      E, A
        ld      A, 0
        sbc     A, D
        ld      D, A
        ret

        align   2
;;; HL=int(A), truncated toward zero, clamped
ffp_fixi:
        ld      B, D            ; sign
        ld      A, E
        add     A, A
        ld      A, D
        adc     A, A            ; exponent
        sub     127
        jr      C, fix_zero     ; |A|<1
        cp      15
        jr      NC, fixi_clamp
        ld      C, A
        ld      L, H
        ld      A, E
        or      80H
        ld      H, A            ; HL=A*2^(15-exponent+127)
        ld      A, 15
        sub     C               ; places to shift right, 1 to 15
        cp      8
        jr      C, fixi_bits
        ld      L, H
        ld      H, 0
        sub     8
        jr      Z, fixi_sign
fixi_bits:
        srl     H
        rr      L
        dec     A
        jr      NZ, fixi_bits
fixi_sign:
        bit     7, B
        ret     Z
        xor     A
        sub     L
        ld      L, A
        sbc     A, A
        sub     H
        ld      H, A
        ret
fixi_clamp:
        ld      HL, 7FFFH
        bit     7, B
        ret     Z
        inc     HL              ; 8000H
        ret
fix_zero:
        ld      HL, 0
        ld      D, H
        ld      E, L
        ret

        align   2
;;; DE:HL=int(A), truncated toward zero, clamped
ffp_fixl:
        ld      B, D            ; sign
        ld      A, E
        add     A, A
        ld      A, D
        adc     A, A            ; exponent
        sub     127
        jr      C, fix_zero     ; |A|<1
        cp      31
        jr      NC, fixl_clamp
        ld      C, A
        ld      A, E
        or      80H
        ld      D, A
        ld      E, H
        ld      H, L
        ld      L, 0            ; DE:HL=A*2^(31-exponent+127)
        ld      A, 31
        sub     C               ; places to shift right, 1 to 31
fixl_bytes:
        cp      8
        jr      C, fixl_bits
        ld      L, H
        ld      H, E
        ld      E, D
        ld      D, 0
        sub     8
        jr      fixl_bytes
fixl_bits:
        or      A
        jr      Z, fixl_sign
fixl_loop:
        srl     D
        rr      E
        rr      H
        rr      L
        dec     A
        jr      NZ, fixl_loop
fixl_sign:
        bit     7, B
        ret     Z
        jp      neg32
fixl_clamp:
        ld      DE, 7FFFH
        ld      HL, 0FFFFH
        bit     7, B
        ret     Z
        inc     DE
        inc     HL              ; 80000000H
        ret
