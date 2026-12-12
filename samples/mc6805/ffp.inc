;;; -*- mode: asm; mode: flyspell-prog; -*-

;;; Our own fast floating point, in the spirit of MC68343 FFP: single
;;; precision in the IEEE layout, but no rounding (mantissas truncate),
;;; no NaN, infinity or denormals (a biased exponent of 0 is zero) and
;;; no flags. A zero result is +0, overflow clamps to the largest float
;;; of the sign (7F7FFFFF), so no result has exponent FF and no operand
;;; should, and underflow gives +0. FMUL drops the low by low partial
;;; product.
;;;
;;; MC6805 code, which the MC68HC05 build shares; FMUL is in each
;;; build's ffp_fmul.inc. The A register points to the float A and X to
;;; the float B, both in page 0, and the result goes to FPA, which A or
;;; B may be. The entries change A, X and the page 0 at FFP_WORK
;;; (ffp_entry.inc), and B stays as it is.

;;; Working space
fSG:    equ     FFP_WORK+4      ; result sign, $80 or 0
fEH:    equ     FFP_WORK+5      ; result exponent, 16 bits
fEL:    equ     FFP_WORK+6
fPA:    equ     FFP_WORK+7      ; A's pointer
fPB:    equ     FFP_WORK+8      ; B's pointer
fNG:    equ     FFP_WORK+9      ; FADD: $80 to negate B
fOP:    equ     FFP_WORK+10     ; FADD: bit 7 set to subtract
fD:     equ     FFP_WORK+11     ; exponent difference, or a count
fEB:    equ     FFP_WORK+12     ; B's exponent
fPS:    equ     FFP_WORK+13     ; FADD: the smaller's pointer
fM3:    equ     FPA+1           ; result mantissa, 32 bits, its top 24
fM2:    equ     FPA+2           ; in FPA, where pack leaves them
fM1:    equ     FPA+3
fM0:    equ     FFP_WORK+17
fT3:    equ     FFP_WORK+18     ; FADD: the smaller mantissa aligned
fT2:    equ     FFP_WORK+19     ; FDIV: the remainder
fT1:    equ     FFP_WORK+20
fT0:    equ     FFP_WORK+21
fA2:    equ     FFP_WORK+18     ; FMUL: A's mantissa
fA1:    equ     FFP_WORK+19
fA0:    equ     FFP_WORK+20
fB2:    equ     FFP_WORK+22     ; FMUL, FDIV: B's mantissa
fB1:    equ     FFP_WORK+23
fB0:    equ     FFP_WORK+24
fQL:    equ     FFP_WORK+25     ; a 16-bit temporary
fQH:    equ     FFP_WORK+26
fPL:    equ     FFP_WORK+27     ; FADD: the larger's pointer

;;; FPA=A*B
;;; The mantissa product's top 32 bits without the low by low partial
;;; product, from the 8x8 products of ffp_fmul.inc: eight, or five when
;;; A and B are the same float, as in a square.
ffp_fmul:
        sta     fPA
        stx     fPB
        cmp     fPB
        beq     fmul_same
        lda     1,x
        lsla
        lda     ,x
        rola                    ; B's exponent
        beq     fmul_zero
        sta     fEL
        lda     ,x
        and     #$80
        sta     fSG
        lda     3,x
        sta     fB0
        lda     2,x
        sta     fB1
        lda     1,x
        ora     #$80
        sta     fB2             ; B's mantissa
        ldx     fPA
        clr     fEH
        lda     1,x
        lsla
        lda     ,x
        rola                    ; A's exponent
        beq     fmul_zero
        add     fEL
        sta     fEL
        bcc     fmul_sign
        inc     fEH             ; the sum of the exponents
fmul_sign:
        lda     ,x
        and     #$80
        eor     fSG
        sta     fSG             ; result sign
        lda     3,x
        sta     fA0
        lda     2,x
        sta     fA1
        lda     1,x
        ora     #$80
        sta     fA2             ; A's mantissa
        jmp     fmul_general
fmul_zero:
        jmp     pack_zero
fmul_same:
        clr     fEH
        clr     fSG
        lda     1,x
        lsla
        lda     ,x
        rola                    ; the exponent
        beq     fmul_zero
        lsla
        rol     fEH
        sta     fEL             ; twice it
        lda     3,x
        sta     fB0
        lda     2,x
        sta     fB1
        lda     1,x
        ora     #$80
        sta     fB2             ; the mantissa
        jmp     fmul_square
;;; FMUL's end: the exponent sum less the bias, the mantissa normalized
fmul_normalize:
        lda     fEL
        sub     #127
        sta     fEL
        bcc     fmul_top
        dec     fEH
fmul_top:
        lda     fM3
        bmi     fmul_carry
        lsl     fM0
        rol     fM1
        rol     fM2
        rol     fM3
        bra     pack
fmul_carry:
        inc     fEL
        bne     pack
        inc     fEH

;;; FPA=the float of sign fSG, exponent fEH:fEL and the mantissa
;;; fM3:fM2:fM1 already in FPA+1: +0 for an exponent below 1, the
;;; largest float of the sign above 254. pack_el takes fEH as 0.
pack:
        lda     fEH
        bmi     pack_zero
        bne     pack_max
pack_el:
        lda     fEL
        beq     pack_zero
        cmp     #$FF
        beq     pack_max
        lsra                    ; C=exponent bit 0
        ora     fSG
        sta     FPA
        bcs     pack_return     ; the hidden bit stands for it
        bclr    7,FPA+1
pack_return:
        rts
pack_zero:
        clr     FPA
        clr     FPA+1
        clr     FPA+2
        clr     FPA+3
        rts
pack_max:
        lda     fSG
        ora     #$7F
        sta     FPA
        lda     #$7F
        sta     FPA+1
        lda     #$FF
        sta     FPA+2
        sta     FPA+3
        rts

;;; FADD's early exits
;;; B is zero: A, or +0 for a zero A
fadd_b_zero:
        ldx     fPA
        lda     1,x
        lsla
        lda     ,x
        rola
        beq     pack_zero
        lda     ,x
        sta     FPA
        lda     1,x
        sta     FPA+1
        lda     2,x
        sta     FPA+2
        lda     3,x
        sta     FPA+3
        rts
;;; A is zero: B, with its sign in fSG
fadd_a_zero:
        ldx     fPB
;;; The smaller is lost: the larger at X, with its sign in fSG
fadd_larger:
        lda     ,x
        and     #$7F
        sta     fD
        lda     fSG
        and     #$80
        ora     fD
        sta     FPA
        lda     1,x
        sta     FPA+1
        lda     2,x
        sta     FPA+2
        lda     3,x
        sta     FPA+3
        rts

;;; FPA=A-B, as A+(-B)
ffp_fsub:
        sta     fPA
        lda     #$80
        bra     fadd_sign
;;; FPA=A+B
;;; Mantissas add as 32 bits, the low byte a guard for what the smaller
;;; operand loses to its alignment.
ffp_fadd:
        sta     fPA
        clra
fadd_sign:
        sta     fNG
        stx     fPB
        lda     1,x
        lsla
        lda     ,x
        rola                    ; B's exponent
        beq     fadd_b_zero
        sta     fEB
        lda     ,x
        eor     fNG
        and     #$80
        sta     fSG             ; B's sign, for when B is the larger
        ldx     fPA
        lda     1,x
        lsla
        lda     ,x
        rola                    ; A's exponent
        beq     fadd_a_zero
        sta     fEL
        lda     ,x
        and     #$80
        eor     fSG
        sta     fOP             ; bit 7: the signs differ
        lda     fEL
        sub     fEB             ; exponent difference
        bhs     fadd_a_larger
        nega
        sta     fD
        lda     fEB
        sta     fEL             ; B's exponent and sign
        stx     fPS             ; A is the smaller
        ldx     fPB
        bra     fadd_ordered
;;; Exponent differences of 8 and more
fadd_lost:
        ldx     fPL
        jmp     fadd_larger     ; the smaller is lost
fadd_bytes1:
        cmp     #16
        bhs     fadd_bytes2
        clr     fT3
        lda     3,x
        sta     fT0
        lda     2,x
        sta     fT1
        lda     1,x
        ora     #$80
        sta     fT2
        bra     fadd_bits
fadd_bytes2:
        cmp     #24
        bhs     fadd_bytes3
        clr     fT3
        clr     fT2
        lda     2,x
        sta     fT0
        lda     1,x
        ora     #$80
        sta     fT1
        bra     fadd_bits
fadd_bytes3:
        cmp     #25
        bhs     fadd_lost
        clr     fT3
        clr     fT2
        clr     fT1
        lda     1,x
        ora     #$80
        sta     fT0
        bra     fadd_shifted    ; 24, no bits
fadd_a_larger:
        sta     fD
        lda     ,x
        and     #$80
        sta     fSG             ; A's exponent and sign
        lda     fPB
        sta     fPS             ; B is the smaller
fadd_ordered:
        stx     fPL
        ldx     fPS
        lda     fD
        cmp     #8
        bhs     fadd_bytes1
        clr     fT0             ; the smaller mantissa, shifted bytes
        lda     3,x
        sta     fT1
        lda     2,x
        sta     fT2
        lda     1,x
        ora     #$80
        sta     fT3
        lda     fD
        beq     fadd_shifted
fadd_bits:
        ldx     fD
        lda     fadd_shifts,x
        tax
        jmp     fadd_shift7,x
fadd_shift7:
        lsr     fT3
        ror     fT2
        ror     fT1
        ror     fT0
        lsr     fT3
        ror     fT2
        ror     fT1
        ror     fT0
        lsr     fT3
        ror     fT2
        ror     fT1
        ror     fT0
        lsr     fT3
        ror     fT2
        ror     fT1
        ror     fT0
        lsr     fT3
        ror     fT2
        ror     fT1
        ror     fT0
        lsr     fT3
        ror     fT2
        ror     fT1
        ror     fT0
        lsr     fT3
        ror     fT2
        ror     fT1
        ror     fT0
fadd_shifted:
        ldx     fPL
        lda     fOP
        bmi     fadd_sub
        lda     3,x             ; the larger's guard byte is 0
        add     fT1
        sta     fM1
        lda     2,x
        adc     fT2
        sta     fM2
        lda     1,x
        ora     #$80
        adc     fT3
        sta     fM3
        bcc     fadd_pack
        ror     fM3             ; carry: one bit right
        ror     fM2
        ror     fM1
        inc     fEL
fadd_pack:
        jmp     pack_el
fadd_sub:
        clra
        sub     fT0
        sta     fM0
        lda     3,x
        sbc     fT1
        sta     fM1
        lda     2,x
        sbc     fT2
        sta     fM2
        lda     1,x
        ora     #$80
        sbc     fT3
        sta     fM3
        bcc     fadd_norm
        com     fM3             ; B was the larger, at the same exponent
        com     fM2
        com     fM1
        neg     fM0
        bne     fadd_negated
        inc     fM1
        bne     fadd_negated
        inc     fM2
        bne     fadd_negated
        inc     fM3
fadd_negated:
        lda     fSG
        eor     #$80
        sta     fSG
fadd_norm:
        lda     fM3
        bmi     fadd_pack
        bne     fadd_norm_bits
        ora     fM2
        ora     fM1
        ora     fM0
        beq     fadd_zero       ; all bits cancelled
fadd_norm_bytes:
        lda     fEL
        sub     #8
        bls     fadd_zero       ; underflow
        sta     fEL
        lda     fM2
        sta     fM3
        lda     fM1
        sta     fM2
        lda     fM0
        sta     fM1
        clr     fM0
        lda     fM3
        bmi     fadd_pack
        beq     fadd_norm_bytes
fadd_norm_bits:
        dec     fEL
        beq     fadd_zero
        lsl     fM0
        rol     fM1
        rol     fM2
        rol     fM3
        bpl     fadd_norm_bits
        jmp     pack_el
fadd_zero:
        jmp     pack_zero
;;; Where in fadd_shift7 to shift the smaller right by its exponent
;;; difference modulo 8
fadd_shifts:
        fcb     56,48,40,32,24,16,8,0
        fcb     56,48,40,32,24,16,8,0
        fcb     56,48,40,32,24,16,8,0
        fcb     56

;;; CC=A-B: C set when A<B and Z when A=B, as CMP of unsigned integers
;;; sets them, for BHI, BLO, BEQ and the like.
ffp_fcmp:
        sta     fPA
        stx     fPB
        lda     ,x
        beq     fcmp_slow
        bmi     fcmp_slow
        ldx     fPA
        lda     ,x
        beq     fcmp_slow
        bpl     fcmp_bytes      ; both positive and not zero
fcmp_slow:
        ldx     fPB
        bsr     fcmp_class
        sta     fD              ; B's class
        ldx     fPA
        bsr     fcmp_class      ; A's class
        cmp     fD
        bne     fcmp_return     ; the classes order them
        cmp     #$40
        beq     fcmp_return     ; zeros are equal
        tsta
        bmi     fcmp_magnitude
        lda     fPB             ; negatives: compare B with A
        stx     fPB
        sta     fPA
fcmp_magnitude:
        ldx     fPA
        lda     ,x
fcmp_bytes:
        ldx     fPB
        cmp     ,x
        bne     fcmp_return
        ldx     fPA
        lda     1,x
        ldx     fPB
        cmp     1,x
        bne     fcmp_return
        ldx     fPA
        lda     2,x
        ldx     fPB
        cmp     2,x
        bne     fcmp_return
        ldx     fPA
        lda     3,x
        ldx     fPB
        cmp     3,x
fcmp_return:
        rts
;;; A=the class of the float at X: 0 negative, $40 zero, $80 positive
fcmp_class:
        lda     1,x
        lsla
        lda     ,x
        rola                    ; exponent, C=sign
        beq     fcmp_zero
        bcs     fcmp_negative
        lda     #$80
        rts
fcmp_negative:
        clra
        rts
fcmp_zero:
        lda     #$40
        rts

;;; FPA=A/B; B=0 gives the largest float of the sign, else A=0 gives 0
;;; Restoring division of the 24-bit mantissas, one quotient bit a step.
ffp_fdiv:
        sta     fPA
        stx     fPB
        tax
        lda     ,x
        ldx     fPB
        eor     ,x
        and     #$80
        sta     fSG             ; result sign
        lda     1,x
        lsla
        lda     ,x
        rola                    ; B's exponent
        bne     fdiv_b
        jmp     pack_max        ; B=0
fdiv_b:
        sta     fEB
        lda     3,x
        sta     fB0
        lda     2,x
        sta     fB1
        lda     1,x
        ora     #$80
        sta     fB2             ; B's mantissa
        ldx     fPA
        lda     1,x
        lsla
        lda     ,x
        rola                    ; A's exponent
        bne     fdiv_a
        jmp     pack_zero       ; A=0
fdiv_a:
        clr     fEH
        sub     fEB
        bcc     fdiv_e
        dec     fEH
fdiv_e:
        add     #127
        sta     fEL
        bcc     fdiv_e127
        inc     fEH             ; exponent difference+127
fdiv_e127:
        clr     fT3
        lda     3,x
        sta     fT0
        lda     2,x
        sta     fT1
        lda     1,x
        ora     #$80
        sta     fT2             ; A's mantissa
        cmp     fB2
        bne     fdiv_compared
        lda     fT1
        cmp     fB1
        bne     fdiv_compared
        lda     fT0
        cmp     fB0
fdiv_compared:
        bhs     fdiv_start
        lsl     fT0             ; A's mantissa is the smaller: double it
        rol     fT1
        rol     fT2
        rol     fT3
        lda     fEL
        bne     fdiv_dec
        dec     fEH
fdiv_dec:
        dec     fEL
fdiv_start:
        lda     #24
        sta     fD
fdiv_loop:
        lda     fT0
        sub     fB0
        sta     fQL
        lda     fT1
        sbc     fB1
        sta     fQH
        lda     fT2
        sbc     fB2
        tax
        lda     fT3
        sbc     #0
        bcs     fdiv_zero_bit
        sta     fT3             ; the remainder minus B
        stx     fT2
        lda     fQH
        sta     fT1
        lda     fQL
        sta     fT0
        sec
        bra     fdiv_bit
fdiv_zero_bit:
        clc
fdiv_bit:
        rol     fM1
        rol     fM2
        rol     fM3
        lsl     fT0
        rol     fT1
        rol     fT2
        rol     fT3
        dec     fD
        bne     fdiv_loop
        jmp     pack

;;; FPA=float(X:A), X the high byte
ffp_flti:
        stx     fM3
        sta     fM2
        clr     fM1
        txa
        and     #$80
        sta     fSG
        beq     flti_positive
        com     fM3
        neg     fM2
        bne     flti_positive
        inc     fM3
flti_positive:
        lda     #142
        sta     fEL
        lda     fM3
        bne     flti_bits
        lda     fM2
        beq     flti_zero
        sta     fM3
        clr     fM2
        lda     #134
        sta     fEL
        lda     fM3
flti_bits:
        bmi     flti_pack
flti_loop:
        dec     fEL
        lsl     fM2
        rol     fM3
        bpl     flti_loop
flti_pack:
        jmp     pack_el
flti_zero:
        jmp     pack_zero

;;; FPA=float(the 32-bit integer at X)
ffp_fltl:
        lda     3,x
        sta     fM0
        lda     2,x
        sta     fM1
        lda     1,x
        sta     fM2
        lda     ,x
        sta     fM3
        and     #$80
        sta     fSG
        beq     fltl_positive
        com     fM3
        com     fM2
        com     fM1
        neg     fM0
        bne     fltl_positive
        inc     fM1
        bne     fltl_positive
        inc     fM2
        bne     fltl_positive
        inc     fM3
fltl_positive:
        lda     #158
        sta     fEL
fltl_bytes:
        lda     fM3
        bne     fltl_bits
        ora     fM2
        ora     fM1
        ora     fM0
        beq     flti_zero
        lda     fM2
        sta     fM3
        lda     fM1
        sta     fM2
        lda     fM0
        sta     fM1
        clr     fM0
        lda     fEL
        sub     #8
        sta     fEL
        bra     fltl_bytes
fltl_bits:
        bmi     flti_pack
fltl_loop:
        dec     fEL
        lsl     fM0
        rol     fM1
        rol     fM2
        rol     fM3
        bpl     fltl_loop
        jmp     pack_el

;;; X:A=int(the float at X), X the high byte; out of range clamps
ffp_fixi:
        lda     1,x
        lsla
        lda     ,x
        rola                    ; exponent
        cmp     #127
        blo     fixi_zero       ; below 1
        cmp     #142
        bhs     fixi_clamp
        sta     fD
        lda     #142
        sub     fD
        sta     fD              ; right shifts, 1 to 15
        lda     ,x
        sta     fSG
        lda     2,x
        sta     fM2
        lda     1,x
        ora     #$80
        sta     fM3
        lda     fD
        cmp     #8
        blo     fixi_bits
        sub     #8
        sta     fD
        lda     fM3
        sta     fM2
        clr     fM3
        lda     fD
        beq     fixi_signed
fixi_bits:
        lsr     fM3
        ror     fM2
        dec     fD
        bne     fixi_bits
fixi_signed:
        ldx     fM3
        lda     fM2
        tst     fSG
        bpl     fixi_return
        comx
        nega
        bne     fixi_return
        incx
fixi_return:
        rts
fixi_zero:
        clrx
        clra
        rts
fixi_clamp:
        lda     ,x
        bmi     fixi_min
        ldx     #$7F
        lda     #$FF
        rts
fixi_min:
        ldx     #$80
        clra
        rts

;;; FPA=the 32-bit int(the float at X); out of range clamps
ffp_fixl:
        lda     1,x
        lsla
        lda     ,x
        rola                    ; exponent
        cmp     #127
        blo     fixl_zero       ; below 1
        cmp     #158
        bhs     fixl_clamp
        sta     fD
        lda     #158
        sub     fD
        sta     fD              ; right shifts, 1 to 31
        lda     ,x
        sta     fSG
        clr     fM0
        lda     3,x
        sta     fM1
        lda     2,x
        sta     fM2
        lda     1,x
        ora     #$80
        sta     fM3
fixl_bytes:
        lda     fD
        cmp     #8
        blo     fixl_bits
        sub     #8
        sta     fD
        lda     fM1
        sta     fM0
        lda     fM2
        sta     fM1
        lda     fM3
        sta     fM2
        clr     fM3
        bra     fixl_bytes
fixl_bits:
        tsta
        beq     fixl_signed
fixl_loop:
        lsr     fM3
        ror     fM2
        ror     fM1
        ror     fM0
        dec     fD
        bne     fixl_loop
fixl_signed:
        tst     fSG
        bpl     fixl_store
        com     fM3
        com     fM2
        com     fM1
        neg     fM0
        bne     fixl_store
        inc     fM1
        bne     fixl_store
        inc     fM2
        bne     fixl_store
        inc     fM3
fixl_store:
        lda     fM3
        sta     FPA
        lda     fM2
        sta     FPA+1
        lda     fM1
        sta     FPA+2
        lda     fM0
        sta     FPA+3
        rts
fixl_zero:
        jmp     pack_zero
fixl_clamp:
        lda     ,x
        bmi     fixl_min
        lda     #$7F
        sta     FPA
        lda     #$FF
        sta     FPA+1
        sta     FPA+2
        sta     FPA+3
        rts
fixl_min:
        lda     #$80
        sta     FPA
        clr     FPA+1
        clr     FPA+2
        clr     FPA+3
        rts
