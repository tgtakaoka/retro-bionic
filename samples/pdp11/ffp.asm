;;; -*- mode: asm; mode: flyspell-prog; -*-
        include "pdp11.inc"
        include "ffp_entry.inc"

;;; Our own fast floating point, in the spirit of MC68343 FFP: single
;;; precision in the IEEE layout, but no rounding (mantissas truncate),
;;; no NaN, infinity or denormals (a biased exponent of 0 is zero) and
;;; no flags. A zero result is +0, overflow clamps to the largest float
;;; of the sign (077577 177777), so no result has exponent 377 and no
;;; operand should, and underflow gives +0. FMUL drops the low by low
;;; partial product.
;;;
;;; In base PDP-11 code, which the DCT11 runs: no MUL, DIV or ASH, so
;;; products are shift and add, a bit at a time, and alignments go a
;;; byte at a time and then a bit. A register operation takes 4
;;; microcycles and an indexed fetch 9, so a table of quarter squares
;;; would not pay: four 8-bit products from it and their sums cost as
;;; much as the 16 steps of 14 microcycles a 16-bit product takes.
;;;
;;; A float is two words, its high word (sign, exponent and the
;;; mantissa's top 7 bits) first, in memory as FP11 keeps its F format
;;; and in registers as EIS keeps a long: A and the result in R0:R1, B
;;; in R2:R3, R0 and R2 the high words. An integer is R1, a long R0:R1.
;;; Each entry may change R2 and R3, FIXI R0 too, keeps R4 and R5 and
;;; leaves nothing below SP; FCMP keeps every register.
;;;
;;; Firmware at FFP, entered through a jump table in ffp_entry.inc's
;;; order, 4 bytes a slot. The fmandel_ffp cast loads it from the SD
;;; card as pdp11/ffp.hex.

        org     FFP
        jmp     @#fadd
        jmp     @#fsub
        jmp     @#fmul
        jmp     @#fdiv
        jmp     @#fcmp
        jmp     @#flti
        jmp     @#fltl
        jmp     @#fixi
        jmp     @#fixl

;;; A=A-B
fsub:
        add     #-100000, r2    ; -B: the sign flips
;;; A=A+B
;;; Mantissas add as 32 bits: A's in R0:R1 and B's in R2:R3, the high
;;; parts 8 bits, and a guard byte, the high byte of R5, for what B
;;; loses to its alignment. The guard matters only to a difference,
;;; which it may borrow from and which may shift it in.
fadd:
        mov     r4, -(sp)
        mov     r5, -(sp)
        mov     r0, r4
        asl     r4              ; |A|'s high word, its exponent in the high byte
        mov     r2, r5
        asl     r5              ; |B|'s
        cmp     r4, r5
        bne     fadd_order
        cmp     r1, r3
fadd_order:
        bhis    fadd_ordered
        xor     r0, r2          ; swap A and B, so that |A|>=|B|
        xor     r2, r0
        xor     r0, r2
        xor     r1, r3
        xor     r3, r1
        xor     r1, r3
        xor     r4, r5
        xor     r5, r4
        xor     r4, r5
fadd_ordered:
        bic     #377, r5        ; B's exponent*400
        beq     fadd_b_zero
        bic     #377, r4        ; A's
        sub     r5, r4
        swab    r4
        asl     r4              ; R4=exponent difference*2
        mov     r0, r5
        xor     r2, r5
        bmi     fadd_sub        ; the signs differ
        cmp     r4, #24.*2
        bhis    fadd_exit       ; B is lost: A
        mov     r0, r5
        bic     #177, r5        ; R5=sign and exponent of the result
        bic     #177600, r0
        bis     #200, r0        ; R0:R1=A's mantissa
        bic     #177600, r2
        bis     #200, r2        ; R2:R3=B's
        cmp     r4, #8.*2
        blo     fadd_add_bits
        cmp     r4, #16.*2
        bhis    fadd_add_16
        clrb    r3              ; B>>8
        bisb    r2, r3
        swab    r3
        clr     r2
        sub     #8.*2, r4
        jmp     @fadd_add_tab(r4)
fadd_add_16:
        mov     r2, r3          ; B>>16
        clr     r2
        sub     #16.*2, r4
fadd_add_bits:
        jmp     @fadd_add_tab(r4)
fadd_add_tab:
        .word   fadd_add_0, fadd_add_1, fadd_add_2, fadd_add_3
        .word   fadd_add_4, fadd_add_5, fadd_add_6, fadd_add_7
fadd_add_7:
        asr     r2
        ror     r3
fadd_add_6:
        asr     r2
        ror     r3
fadd_add_5:
        asr     r2
        ror     r3
fadd_add_4:
        asr     r2
        ror     r3
fadd_add_3:
        asr     r2
        ror     r3
fadd_add_2:
        asr     r2
        ror     r3
fadd_add_1:
        asr     r2
        ror     r3
fadd_add_0:
        add     r3, r1
        adc     r0
        add     r2, r0
        bit     #400, r0
        beq     fadd_pack
        asr     r0              ; carry out: one place right
        ror     r1
        add     #200, r5
        mov     r5, r4
        bic     #100000, r4
        cmp     r4, #077600
        beq     fadd_clamp      ; exponent 377
fadd_pack:
        bic     #177600, r0
        bis     r5, r0
fadd_exit:
        mov     (sp)+, r5
        mov     (sp)+, r4
        rts     pc
fadd_b_zero:
        bic     #377, r4
        bne     fadd_exit       ; B's exponent is 0: A
fadd_zero:
        clr     r0              ; A's too: +0
        clr     r1
        br      fadd_exit
fadd_clamp:
        bic     #077777, r5
        bis     #077577, r5
        mov     r5, r0
        mov     #177777, r1
        br      fadd_exit

;;; A-B for |A|>=|B|, R4=exponent difference*2
fadd_sub:
        cmp     r4, #25.*2
        bhis    fadd_exit       ; B is lost: A
        mov     r0, -(sp)
        bic     #177, (sp)      ; sign and exponent of the result
        bic     #177600, r0
        bis     #200, r0        ; R0:R1=A's mantissa
        bic     #177600, r2
        bis     #200, r2        ; R2:R3=B's
        clr     r5              ; R5 high byte: B's guard
        cmp     r4, #8.*2
        blo     fadd_sub_bits
        cmp     r4, #16.*2
        bhis    fadd_sub_16
        mov     r3, r5          ; B>>8
        swab    r5
        clrb    r5
        clrb    r3
        bisb    r2, r3
        swab    r3
        clr     r2
        sub     #8.*2, r4
        jmp     @fadd_sub_tab(r4)
fadd_sub_16:
        cmp     r4, #24.*2
        beq     fadd_sub_24
        mov     r3, r5          ; B>>16
        clrb    r5
        mov     r2, r3
        clr     r2
        sub     #16.*2, r4
fadd_sub_bits:
        jmp     @fadd_sub_tab(r4)
fadd_sub_24:
        mov     r2, r5          ; B>>24
        swab    r5
        clr     r3
        clr     r2
        br      fadd_sub_0
fadd_sub_tab:
        .word   fadd_sub_0, fadd_sub_1, fadd_sub_2, fadd_sub_3
        .word   fadd_sub_4, fadd_sub_5, fadd_sub_6, fadd_sub_7
fadd_sub_7:
        asr     r2
        ror     r3
        ror     r5
fadd_sub_6:
        asr     r2
        ror     r3
        ror     r5
fadd_sub_5:
        asr     r2
        ror     r3
        ror     r5
fadd_sub_4:
        asr     r2
        ror     r3
        ror     r5
fadd_sub_3:
        asr     r2
        ror     r3
        ror     r5
fadd_sub_2:
        asr     r2
        ror     r3
        ror     r5
fadd_sub_1:
        asr     r2
        ror     r3
        ror     r5
fadd_sub_0:
        clrb    r5              ; the guard is a byte
        neg     r5              ; C=borrow
        sbc     r1
        sbc     r0
        sub     r3, r1
        sbc     r0
        sub     r2, r0          ; R0:R1:R5=A-B
        tstb    r0
        bmi     fadd_sub_pack   ; normalized
        clr     r2              ; R2=left shifts*200
        mov     #200, r3
fadd_norm:
        tst     r0
        bne     fadd_norm_bit
        mov     r1, r0          ; a byte left
        bis     r5, r0
        beq     fadd_sub_zero   ; A=B
        mov     r1, r0
        clrb    r0
        swab    r0
        swab    r1
        clrb    r1
        swab    r5
        bisb    r5, r1
        clr     r5
        add     #8.*200, r2
        br      fadd_norm
fadd_norm_bit:
        tstb    r0
        bmi     fadd_norm_done
        asl     r5
        rol     r1
        rol     r0
        add     r3, r2
        br      fadd_norm_bit
fadd_norm_done:
        mov     (sp)+, r4       ; sign and exponent
        mov     r4, r3
        bic     #100000, r3
        cmp     r2, r3
        bhis    fadd_sub_underflow
        sub     r2, r4
        bic     #177600, r0
        bis     r4, r0
        br      fadd_sub_exit
fadd_sub_pack:
        bic     #177600, r0
        bis     (sp)+, r0
fadd_sub_exit:
        mov     (sp)+, r5
        mov     (sp)+, r4
        rts     pc
fadd_sub_zero:
        tst     (sp)+
fadd_sub_underflow:
        clr     r0
        clr     r1
        br      fadd_sub_exit

;;; FMUL's zero for a zero operand, before it to be in reach
fmul_zero:
        tst     (sp)+
        clr     r0
        clr     r1
        mov     (sp)+, r5
        mov     (sp)+, r4
        rts     pc

;;; A=A*B
;;; With A's mantissa A1:A0, A1 its high 16 bits and A0 the low 8, and
;;; B's B1:B0 the same, the product is A1*B1+(A1*B0)/2^8+(A0*B1)/2^8,
;;; each quotient truncated: A1*B/2^8 from B's 24 bits plus A0*B1/2^8,
;;; or A1*A1+2*(A1*A0/2^8) for a square.
;;;
;;; Each product is shift and add, the multiplier's bits from the low
;;; end: a set bit adds the multiplicand to the high word, then the
;;; high word and the multiplier shift right together, the carry into
;;; the high word, the high word's low bit into the multiplier's top as
;;; the multiplier's next bit comes out into C. After n steps the high
;;; word is the product/2^n, truncated, the product's low bits in the
;;; multiplier's word.
fmul:
        mov     r4, -(sp)
        mov     r5, -(sp)
        mov     r0, -(sp)
        xor     r2, (sp)        ; (SP) bit 15: sign of the product
        mov     r0, r4
        bic     #100177, r4     ; A's exponent*200
        beq     fmul_zero
        mov     r2, r5
        bic     #100177, r5     ; B's
        beq     fmul_zero
        add     r4, r5          ; R5=sum of the exponents*200
        mov     r1, r4
        clrb    r4
        bisb    r0, r4
        swab    r4
        bis     #100000, r4     ; R4=A1, A0 the low byte of R1
        cmp     r0, r2
        bne     fmul_ab_j
        cmp     r1, r3
        beq     fmul_sqr
fmul_ab_j:
        jmp     fmul_ab
fmul_sqr:
        mov     r5, -(sp)
        clr     r5              ; R5=A1*A0/2^8, 8 steps
        ror     r1
        bcc     .+4
        add     r4, r5
        ror     r5
        ror     r1
        bcc     .+4
        add     r4, r5
        ror     r5
        ror     r1
        bcc     .+4
        add     r4, r5
        ror     r5
        ror     r1
        bcc     .+4
        add     r4, r5
        ror     r5
        ror     r1
        bcc     .+4
        add     r4, r5
        ror     r5
        ror     r1
        bcc     .+4
        add     r4, r5
        ror     r5
        ror     r1
        bcc     .+4
        add     r4, r5
        ror     r5
        ror     r1
        bcc     .+4
        add     r4, r5
        ror     r5
        ror     r1
        mov     r4, r3
        clr     r0              ; R0:R3=A1*A1, 16 steps
        ror     r3
        bcc     .+4
        add     r4, r0
        ror     r0
        ror     r3
        bcc     .+4
        add     r4, r0
        ror     r0
        ror     r3
        bcc     .+4
        add     r4, r0
        ror     r0
        ror     r3
        bcc     .+4
        add     r4, r0
        ror     r0
        ror     r3
        bcc     .+4
        add     r4, r0
        ror     r0
        ror     r3
        bcc     .+4
        add     r4, r0
        ror     r0
        ror     r3
        bcc     .+4
        add     r4, r0
        ror     r0
        ror     r3
        bcc     .+4
        add     r4, r0
        ror     r0
        ror     r3
        bcc     .+4
        add     r4, r0
        ror     r0
        ror     r3
        bcc     .+4
        add     r4, r0
        ror     r0
        ror     r3
        bcc     .+4
        add     r4, r0
        ror     r0
        ror     r3
        bcc     .+4
        add     r4, r0
        ror     r0
        ror     r3
        bcc     .+4
        add     r4, r0
        ror     r0
        ror     r3
        bcc     .+4
        add     r4, r0
        ror     r0
        ror     r3
        bcc     .+4
        add     r4, r0
        ror     r0
        ror     r3
        bcc     .+4
        add     r4, r0
        ror     r0
        ror     r3
        mov     r3, r1
        asl     r5
        adc     r0
        add     r5, r1
        adc     r0              ; R0:R1=product
        mov     (sp)+, r5
fmul_normalize:
        tst     r0
        bmi     fmul_normal
        asl     r1
        rol     r0
        sub     #200, r5
fmul_normal:
        cmp     r5, #126.*200
        blos    fmul_underflow  ; exponent<=0
        cmp     r5, #381.*200
        bhis    fmul_overflow   ; exponent>=377
        sub     #126.*200, r5   ; R5=exponent*200
        clrb    r1
        bisb    r0, r1
        swab    r1
        swab    r0
        bic     #177600, r0
        bis     r5, r0
        tst     (sp)+
        bpl     fmul_exit
        bis     #100000, r0
fmul_exit:
        mov     (sp)+, r5
        mov     (sp)+, r4
        rts     pc
fmul_underflow:
        tst     (sp)+
        clr     r0
        clr     r1
        br      fmul_exit
fmul_overflow:
        mov     (sp)+, r0
        bic     #077777, r0
        bis     #077577, r0
        mov     #177777, r1
        br      fmul_exit
fmul_ab:
        mov     r3, r0
        clrb    r0
        bisb    r2, r0
        swab    r0
        bis     #100000, r0     ; R0=B1
        mov     r5, -(sp)
        clr     r5              ; R5=A0*B1/2^8, 8 steps
        ror     r1
        bcc     .+4
        add     r0, r5
        ror     r5
        ror     r1
        bcc     .+4
        add     r0, r5
        ror     r5
        ror     r1
        bcc     .+4
        add     r0, r5
        ror     r5
        ror     r1
        bcc     .+4
        add     r0, r5
        ror     r5
        ror     r1
        bcc     .+4
        add     r0, r5
        ror     r5
        ror     r1
        bcc     .+4
        add     r0, r5
        ror     r5
        ror     r1
        bcc     .+4
        add     r0, r5
        ror     r5
        ror     r1
        bcc     .+4
        add     r0, r5
        ror     r5
        ror     r1
        clr     r0              ; R0=A1*B/2^24, 24 steps, B0 the low byte of R3
        ror     r3
        bcc     .+4
        add     r4, r0
        ror     r0
        ror     r3
        bcc     .+4
        add     r4, r0
        ror     r0
        ror     r3
        bcc     .+4
        add     r4, r0
        ror     r0
        ror     r3
        bcc     .+4
        add     r4, r0
        ror     r0
        ror     r3
        bcc     .+4
        add     r4, r0
        ror     r0
        ror     r3
        bcc     .+4
        add     r4, r0
        ror     r0
        ror     r3
        bcc     .+4
        add     r4, r0
        ror     r0
        ror     r3
        bcc     .+4
        add     r4, r0
        ror     r0
        ror     r3
        bcc     .+4
        add     r4, r0
        ror     r0
        ror     r3
        bcc     .+4
        add     r4, r0
        ror     r0
        ror     r3
        bcc     .+4
        add     r4, r0
        ror     r0
        ror     r3
        bcc     .+4
        add     r4, r0
        ror     r0
        ror     r3
        bcc     .+4
        add     r4, r0
        ror     r0
        ror     r3
        bcc     .+4
        add     r4, r0
        ror     r0
        ror     r3
        bcc     .+4
        add     r4, r0
        ror     r0
        ror     r3
        bcc     .+4
        add     r4, r0
        ror     r0
        ror     r3
        bisb    #200, r2        ; B's hidden bit
        ror     r2
        bcc     .+4
        add     r4, r0
        ror     r0
        ror     r2
        bcc     .+4
        add     r4, r0
        ror     r0
        ror     r2
        bcc     .+4
        add     r4, r0
        ror     r0
        ror     r2
        bcc     .+4
        add     r4, r0
        ror     r0
        ror     r2
        bcc     .+4
        add     r4, r0
        ror     r0
        ror     r2
        bcc     .+4
        add     r4, r0
        ror     r0
        ror     r2
        bcc     .+4
        add     r4, r0
        ror     r0
        ror     r2
        bcc     .+4
        add     r4, r0
        ror     r0
        ror     r2
        mov     r2, r1          ; R0:R1=A1*B/2^8
        clrb    r1
        swab    r3
        bisb    r3, r1
        add     r5, r1
        adc     r0              ; R0:R1=product
        mov     (sp)+, r5
        jmp     fmul_normalize

;;; A=A/B; B=0 clamps, then A=0 gives 0
;;; Restoring division of the 24-bit mantissas, a quotient bit a step,
;;; the borrow shifted in and the quotient complemented at the end, a
;;; sentinel bit counting the 24 steps.
fdiv:
        mov     r4, -(sp)
        mov     r5, -(sp)
        mov     r0, -(sp)
        xor     r2, (sp)        ; (SP) bit 15: sign of the quotient
        mov     r2, r5
        bic     #100177, r5     ; B's exponent*200
        beq     fdiv_clamp      ; B=0
        mov     r0, r4
        bic     #100177, r4     ; A's
        beq     fdiv_zero       ; A=0
        sub     r5, r4
        mov     r4, -(sp)       ; exponent difference*200
        bic     #177600, r0
        bis     #200, r0        ; R0:R1=A's mantissa
        bic     #177600, r2
        bis     #200, r2        ; R2:R3=B's
        cmp     r0, r2
        bne     fdiv_order
        cmp     r1, r3
fdiv_order:
        bhis    fdiv_start
        asl     r1
        rol     r0
        sub     #200, (sp)
fdiv_start:
        clr     r4
        mov     #1, r5          ; R4:R5=quotient, the sentinel
fdiv_loop:
        cmp     r0, r2
        bne     fdiv_cmp
        cmp     r1, r3
fdiv_cmp:
        blo     fdiv_bit        ; C=1: quotient bit 0
        sub     r3, r1
        sbc     r0
        sub     r2, r0          ; C=0: quotient bit 1
fdiv_bit:
        rol     r5
        rol     r4
        asl     r1
        rol     r0
        bit     #400, r4
        beq     fdiv_loop
        com     r5
        com     r4
        mov     (sp)+, r1
        cmp     r1, #-127.*200
        ble     fdiv_zero       ; exponent<=0
        cmp     r1, #128.*200
        bge     fdiv_clamp      ; exponent>=377
        add     #127.*200, r1
        bic     #177600, r4
        bis     r1, r4
        mov     r4, r0
        mov     r5, r1
        tst     (sp)+
        bpl     fdiv_exit
        bis     #100000, r0
fdiv_exit:
        mov     (sp)+, r5
        mov     (sp)+, r4
        rts     pc
fdiv_zero:
        tst     (sp)+
        clr     r0
        clr     r1
        br      fdiv_exit
fdiv_clamp:
        mov     (sp)+, r0
        bic     #077777, r0
        bis     #077577, r0
        mov     #177777, r1
        br      fdiv_exit

;;; Compare A with B: N and Z as TST sets them for the sign of A-B, V
;;; and C clear, so that the signed branches follow; any float of
;;; exponent 0 is zero.
fcmp:
        mov     r4, -(sp)
        mov     r5, -(sp)
        mov     r0, r4          ; R4=A's high word, 0 for a zero
        bit     #077600, r4
        bne     fcmp_a
        clr     r4
fcmp_a:
        mov     r2, r5          ; R5=B's
        bit     #077600, r5
        bne     fcmp_b
        clr     r5
fcmp_b:
        tst     r4
        bmi     fcmp_a_neg
        tst     r5
        bmi     fcmp_gt
        cmp     r4, r5          ; both positive or zero
        bne     fcmp_mag
        tst     r4
        beq     fcmp_eq         ; both zero
        cmp     r1, r3
fcmp_mag:
        blo     fcmp_lt
        bhi     fcmp_gt
fcmp_eq:
        mov     (sp)+, r5
        mov     (sp)+, r4
        ccc
        sez
        rts     pc
fcmp_a_neg:
        tst     r5
        bpl     fcmp_lt
        cmp     r5, r4          ; both negative, the larger magnitude less
        bne     fcmp_mag
        cmp     r3, r1
        br      fcmp_mag
fcmp_lt:
        mov     (sp)+, r5
        mov     (sp)+, r4
        ccc
        sen
        rts     pc
fcmp_gt:
        mov     (sp)+, r5
        mov     (sp)+, r4
        ccc
        rts     pc

;;; A=float(R1)
flti:
        clr     r0
        mov     r1, r3          ; R3 bit 15: sign
        beq     flti_exit       ; +0
        bpl     flti_pos
        neg     r1
flti_pos:
        mov     #142.*200, r2   ; R2=exponent of R1*2^-16, *200
        bit     #177400, r1
        bne     flti_bits
        swab    r1
        sub     #8.*200, r2
flti_bits:
        tst     r1
        bmi     flti_pack
flti_loop:
        sub     #200, r2
        asl     r1
        bpl     flti_loop
flti_pack:
        mov     r1, r0
        swab    r0
        bic     #177600, r0
        bis     r2, r0
        swab    r1
        clrb    r1
        tst     r3
        bpl     flti_exit
        bis     #100000, r0
flti_exit:
        rts     pc

;;; A=float(R0:R1)
fltl:
        mov     r0, r3          ; R3 bit 15: sign
        bpl     fltl_pos
        neg     r0
        neg     r1
        sbc     r0
fltl_pos:
        mov     #158.*200, r2   ; R2=exponent of R0:R1*2^-32, *200
        tst     r0
        bne     fltl_byte
        tst     r1
        beq     fltl_exit       ; +0
        mov     r1, r0
        clr     r1
        sub     #16.*200, r2
fltl_byte:
        bit     #177400, r0
        bne     fltl_bits
        swab    r0
        swab    r1
        bisb    r1, r0
        clrb    r1
        sub     #8.*200, r2
fltl_bits:
        tst     r0
        bmi     fltl_pack
fltl_loop:
        sub     #200, r2
        asl     r1
        rol     r0
        bpl     fltl_loop
fltl_pack:
        clrb    r1
        bisb    r0, r1
        swab    r1
        swab    r0
        bic     #177600, r0
        bis     r2, r0
        tst     r3
        bpl     fltl_exit
        bis     #100000, r0
fltl_exit:
        rts     pc

;;; R1=int(A), truncated toward zero, clamped
fixi:
        mov     r0, r3          ; R3 bit 15: sign
        mov     r0, r2
        asl     r2
        clrb    r2
        swab    r2              ; R2=exponent
        sub     #142., r2
        bhis    fixi_clamp      ; |A|>=2^15
        add     #142.-127., r2
        bcc     fixi_zero       ; |A|<1
        swab    r1              ; R1=A's high 16 mantissa bits
        bic     #177400, r1
        swab    r0
        clrb    r0
        bis     r0, r1
        bis     #100000, r1
        sub     #15., r2        ; R2=-right shifts
        cmp     r2, #-8.
        bgt     fixi_bits
        clrb    r1
        swab    r1
        add     #8., r2
        beq     fixi_sign
fixi_bits:
        clc
        ror     r1
        inc     r2
        bne     fixi_bits
fixi_sign:
        tst     r3
        bpl     fixi_exit
        neg     r1
fixi_exit:
        rts     pc
fixi_zero:
        clr     r1
        rts     pc
fixi_clamp:
        mov     #077777, r1
        tst     r3
        bpl     fixi_exit
        inc     r1
        rts     pc

;;; R0:R1=int(A), truncated toward zero, clamped
fixl:
        mov     r0, r3          ; R3 bit 15: sign
        mov     r0, r2
        asl     r2
        clrb    r2
        swab    r2              ; R2=exponent
        sub     #158., r2
        bhis    fixl_clamp      ; |A|>=2^31
        add     #158.-127., r2
        bcc     fixl_zero       ; |A|<1
        swab    r0              ; R0:R1=A's mantissa*2^8
        clrb    r0
        swab    r1
        bisb    r1, r0
        clrb    r1
        bis     #100000, r0
        sub     #31., r2        ; R2=-right shifts
        cmp     r2, #-16.
        bgt     fixl_byte
        mov     r0, r1
        clr     r0
        add     #16., r2
fixl_byte:
        cmp     r2, #-8.
        bgt     fixl_bits
        clrb    r1
        bisb    r0, r1
        swab    r1
        clrb    r0
        swab    r0
        add     #8., r2
fixl_bits:
        tst     r2
        beq     fixl_sign
fixl_loop:
        clc
        ror     r0
        ror     r1
        inc     r2
        bne     fixl_loop
fixl_sign:
        tst     r3
        bpl     fixl_exit
        neg     r0
        neg     r1
        sbc     r0
fixl_exit:
        rts     pc
fixl_zero:
        clr     r0
        clr     r1
        rts     pc
fixl_clamp:
        mov     #077777, r0
        mov     #177777, r1
        tst     r3
        bpl     fixl_exit
        clr     r1
        mov     #100000, r0
        rts     pc

