;;; -*- mode: asm; mode: flyspell-prog; -*-

;;; FDIV, FCMP, FLTI, FLTL, FIXI and FIXL of our own fast floating point
;;; (ffp.inc).

;;; FPA=FPA/B; B=0 clamps, then A=0 gives 0
;;; Restoring division of the 24-bit mantissas, one quotient bit a step:
;;; the remainder in MB, the divisor in FB, the quotient in R+1..R+3.
fdiv_clamp:
        ld      EA, =X'FFFF
        st      EA, FPA
        ld      A, SG
        or      A, =X'7F
        ld      E, A
        ld      A, =X'7F
        st      EA, FPA+2
        ret
ffp_fdiv:
        ld      A, FPA+3
        xor     A, 3, P3
        and     A, =X'80
        st      A, SG
        ld      EA, 2, P3
        sl      EA
        ld      A, E            ; B's exponent
        bz      fdiv_clamp      ; B=0
        st      A, TMP
        ld      EA, FPA+2
        sl      EA
        ld      A, E            ; A's exponent
        bnz     fdiv_nz
        jmp     fadd_zero       ; A=0
fdiv_nz:
        st      A, EXP
        ld      A, =0
        st      A, EXP+1
        st      A, TMP+1
        st      A, MB+3
        st      A, FB+3
        ld      EA, EXP
        sub     EA, TMP
        add     EA, =127
        st      EA, EXP         ; exponent difference+127
        ld      EA, 0, P3
        st      EA, FB
        ld      A, 2, P3
        or      A, =X'80
        st      A, FB+2         ; FB=B's mantissa
        ld      EA, FPA
        st      EA, MB
        ld      A, FPA+2
        or      A, =X'80
        st      A, MB+2         ; MB=A's mantissa
        ld      EA, MB+2
        sub     EA, FB+2        ; A=0 for the same high bytes
        bnz     fdiv_order
        ld      EA, MB
        sub     EA, FB
fdiv_order:
        ld      A, S
        bp      fdiv_less       ; CY=0: A's mantissa<B's
        bra     fdiv_start
fdiv_less:
        jsr     fdiv_shl        ; A's mantissa*2
        ld      EA, EXP
        sub     EA, =1
        st      EA, EXP
fdiv_start:
        ld      A, =24
        st      A, CO           ; quotient bits
        ld      EA, =0
        st      EA, R
        st      EA, R+2
fdiv_loop:
        ld      EA, MB
        sub     EA, FB
        st      EA, TMP2
        ld      A, S
        st      A, U            ; CY of the low word
        ld      EA, MB+2
        sub     EA, FB+2
        st      EA, U+1
        ld      A, S
        st      A, DD           ; CY of the high word
        ld      A, U
        bp      fdiv_borrow
fdiv_hi:
        ld      A, DD
        bp      fdiv_bit        ; borrow: no quotient bit
        ld      EA, TMP2        ; remainder-=divisor
        st      EA, MB
        ld      EA, U+1
        st      EA, MB+2
        ld      A, R
        or      A, =1
        st      A, R
fdiv_bit:
        ld      A, CO
        sub     A, =1
        st      A, CO
        bz      fdiv_done
        jsr     fdiv_shl
        ld      EA, R           ; quotient<<1
        add     EA, R
        st      EA, R
        ld      A, S
        st      A, U
        ld      EA, R+2
        add     EA, R+2
        st      EA, R+2
        ld      A, U
        bp      fdiv_loop
        ild     A, R+2
        bra     fdiv_loop
fdiv_borrow:                    ; the high word borrows one more
        ld      EA, U+1
        sub     EA, =1
        st      EA, U+1
        ld      A, S
        and     A, DD
        st      A, DD
        bra     fdiv_hi
fdiv_done:                      ; R=quotient, 24 bits
        ld      EA, R+1
        st      EA, R+2
        ld      A, R
        st      A, R+1
        ld      EA, EXP
        xch     A, E
        bp      fdiv_pos
        jmp     fadd_zero       ; exponent<0
fdiv_pos:
        bnz     fdiv_clamp_j    ; exponent>=256
        xch     A, E
        bnz     fdiv_nz2
        jmp     fadd_zero       ; exponent=0
fdiv_nz2:
        st      A, EL
        xor     A, =X'FF
        bz      fdiv_clamp_j    ; exponent=FF
        jmp     fpack
fdiv_clamp_j:
        jmp     fdiv_clamp
;;; MB=MB*2, 32 bits
fdiv_shl:
        ld      EA, MB
        add     EA, MB
        st      EA, MB
        ld      A, S
        st      A, U
        ld      EA, MB+2
        add     EA, MB+2
        st      EA, MB+2
        ld      A, U
        bp      fdiv_shl_rts
        ild     A, MB+2
fdiv_shl_rts:
        ret

;;; A=sign(FPA-B): 1, 0 or -1; any float of exponent 0 is zero, and the
;;; magnitudes of the others compare as integers.
ffp_fcmp:
        ld      EA, 2, P3
        sl      EA
        ld      A, E
        bz      fcmp_zero       ; B=0
        ld      EA, FPA+2
        sl      EA
        ld      A, E
        bz      fcmp_zero       ; A=0
        ld      A, FPA+3
        xor     A, 3, P3
        bp      fcmp_nz_same
        ld      A, FPA+3        ; signs differ: A's decides
        bp      fcmp_great
        ld      A, =X'FF
        ret
fcmp_nz_same:
        ld      EA, FPA+2
        sub     EA, 2, P3
        ld      T, EA
        ld      A, S
        st      A, CO
        ld      EA, T
        or      A, E
        bnz     fcmp_nz_order
        ld      EA, FPA
        sub     EA, 0, P3
        ld      T, EA
        ld      A, S
        st      A, CO
        ld      EA, T
        or      A, E
        bnz     fcmp_nz_order
        ret                     ; A=0
fcmp_nz_order:                  ; CY=1: A's magnitude above B's
        ld      A, CO
        xor     A, FPA+3
        bp      fcmp_less
        ld      A, =1
        ret
fcmp_zero:
        ld      EA, 0, P3
        st      EA, MB
        ld      EA, 2, P3
        st      EA, MB+2
        jsr     fcmp_key        ; MB=B's key
        ld      EA, MB
        st      EA, FB
        ld      EA, MB+2
        st      EA, FB+2
        ld      EA, FPA
        st      EA, MB
        ld      EA, FPA+2
        st      EA, MB+2
        jsr     fcmp_key        ; MB=A's key
        ld      A, MB+3
        xor     A, FB+3
        bp      fcmp_same
        ld      A, MB+3         ; signs differ
        bp      fcmp_great
fcmp_less:
        ld      A, =X'FF
        ret
fcmp_same:
        ld      EA, MB+2
        sub     EA, FB+2
        st      EA, TMP
        ld      A, S
        st      A, CO
        ld      EA, TMP
        or      A, E
        bnz     fcmp_order
        ld      EA, MB
        sub     EA, FB
        st      EA, TMP
        ld      A, S
        st      A, CO
        ld      EA, TMP
        or      A, E
        bnz     fcmp_order
        ret                     ; A=0
fcmp_order:                     ; CY=1: A's key above B's
        ld      A, CO
        xor     A, MB+3
        bp      fcmp_less       ; above and negative, or below and positive
fcmp_great:
        ld      A, =1
        ret
;;; MB=0 for a zero, the sign bit kept and the magnitude else
fcmp_key:
        ld      EA, MB+2
        sl      EA
        ld      A, E
        bnz     fcmp_key_rts
        ld      EA, =0
        st      EA, MB
        st      EA, MB+2
fcmp_key_rts:
        ret

;;; FPA=float(EA)
ffp_flti:
        st      EA, R+2
        ld      A, =0
        st      A, SG
        st      A, R+1
        ld      A, =142         ; the exponent of EA*2^-16
        st      A, EL
        ld      A, R+3
        bp      flti_pos
        ld      EA, =0
        sub     EA, R+2
        st      EA, R+2
        ld      A, =X'80
        st      A, SG
flti_pos:
        ld      A, R+3
        bnz     flti_bits
        ld      A, R+2
        bnz     flti_byte
        jmp     fadd_zero
flti_byte:
        st      A, R+3
        ld      A, =0
        st      A, R+2
        ld      A, =142-8
        st      A, EL
flti_bits:
        ld      A, R+3
        bp      flti_shift
        jmp     fpack
flti_shift:
        ld      EA, R+2
        sl      EA
        st      EA, R+2
        dld     A, EL
        bra     flti_bits

;;; FPA=float(EA:T), EA the high word
ffp_fltl:
        st      EA, R+2
        ld      EA, T
        st      EA, R
        ld      A, =0
        st      A, SG
        ld      A, =158         ; the exponent of EA:T*2^-32
        st      A, EL
        ld      A, R+3
        bp      fltl_pos
        ld      EA, =0
        sub     EA, R
        st      EA, R
        ld      A, S
        st      A, CO
        ld      EA, =0
        sub     EA, R+2
        st      EA, R+2
        ld      A, CO
        bp      fltl_borrow
        bra     fltl_neg
fltl_borrow:
        ld      EA, R+2
        sub     EA, =1
        st      EA, R+2
fltl_neg:
        ld      A, =X'80
        st      A, SG
fltl_pos:
        ld      EA, R
        or      A, E
        or      A, R+2
        or      A, R+3
        bnz     fltl_bytes
        jmp     fadd_zero
fltl_bytes:
        ld      A, R+3
        bnz     fltl_bits
        ld      EA, R+1         ; a byte left
        st      EA, R+2
        ld      A, R
        st      A, R+1
        ld      A, =0
        st      A, R
        ld      A, EL
        sub     A, =8
        st      A, EL
        bra     fltl_bytes
fltl_bits:
        bp      fltl_shift
        jmp     fpack
fltl_shift:
        ld      EA, R           ; 32 bits one place left
        add     EA, R
        st      EA, R
        ld      A, S
        st      A, CO
        ld      EA, R+2
        add     EA, R+2
        st      EA, R+2
        ld      A, CO
        bp      fltl_shift_c
        ild     A, R+2
fltl_shift_c:
        dld     A, EL
        ld      A, R+3
        bra     fltl_bits

;;; EA=int(FPA), truncated toward zero, clamped
ffp_fixi:
        ld      EA, FPA+2
        sl      EA
        ld      A, E            ; exponent
        sub     A, =127
        bp      fixi_one
fixi_zero:
        ld      EA, =0          ; |A|<1, or an exponent above 127+128
        ret
fixi_one:
        sub     A, =15
        bp      fixi_clamp      ; exponent>=142
        st      A, CO           ; -(1 to 15) places
        ld      EA, FPA+1
        xch     A, E
        or      A, =X'80
        xch     A, E            ; the high 16 bits of the mantissa
fixi_loop:
        sr      EA
        st      EA, TMP
        ild     A, CO
        bz      fixi_sign
        ld      EA, TMP
        bra     fixi_loop
fixi_sign:
        ld      A, FPA+3
        bp      fixi_rts
        ld      EA, =0
        sub     EA, TMP
        ret
fixi_rts:
        ld      EA, TMP
        ret
fixi_clamp:
        ld      A, FPA+3
        bp      fixi_max
        ld      EA, =X'8000
        ret
fixi_max:
        ld      EA, =X'7FFF
        ret

;;; EA:T=int(FPA), EA the high word, truncated toward zero, clamped
ffp_fixl:
        ld      EA, FPA+2
        sl      EA
        ld      A, E            ; exponent
        sub     A, =127
        bp      fixl_one
fixl_zero:
        ld      EA, =0
        ld      T, EA
        ret
fixl_one:
        sub     A, =31
        bp      fixl_clamp      ; exponent>=158
        st      A, CO           ; -(1 to 31) places
        ld      A, =0
        st      A, R
        ld      EA, FPA
        st      EA, R+1
        ld      A, FPA+2
        or      A, =X'80
        st      A, R+3          ; the mantissa*2^8
fixl_bytes:
        ld      A, CO
        add     A, =8
        bp      fixl_bits       ; fewer than 8 places
        st      A, CO
        ld      EA, R+1         ; a byte right
        st      EA, R
        ld      A, R+3
        st      A, R+2
        ld      A, =0
        st      A, R+3
        bra     fixl_bytes
fixl_bits:
        ld      A, CO
        bz      fixl_sign
fixl_loop:
        ld      EA, R           ; one place right
        sr      EA
        st      A, R
        ld      EA, R+1
        sr      EA
        st      A, R+1
        ld      EA, R+2
        sr      EA
        st      EA, R+2
        ild     A, CO
        bnz     fixl_loop
fixl_sign:
        ld      A, FPA+3
        bp      fixl_rts
        ld      EA, =0
        sub     EA, R
        st      EA, R
        ld      A, S
        st      A, CO
        ld      EA, =0
        sub     EA, R+2
        st      EA, R+2
        ld      A, CO
        bp      fixl_borrow
        bra     fixl_rts
fixl_borrow:
        ld      EA, R+2
        sub     EA, =1
        st      EA, R+2
fixl_rts:
        ld      EA, R
        ld      T, EA
        ld      EA, R+2
        ret
fixl_clamp:
        ld      A, FPA+3
        bp      fixl_max
        ld      EA, =0
        ld      T, EA
        ld      EA, =X'8000
        ret
fixl_max:
        ld      EA, =X'FFFF
        ld      T, EA
        ld      EA, =X'7FFF
        ret
