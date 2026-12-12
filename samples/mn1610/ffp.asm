*** -*- mode: asm; mode: flyspell-prog; -*-
        include "mn1610.inc"
        include "ffp_entry.inc"

*** Our own fast floating point, in the spirit of MC68343 FFP: single
*** precision in the IEEE layout, but no rounding (mantissas truncate),
*** no NaN, infinity or denormals (a biased exponent of 0 is zero) and
*** no flags. A zero result is +0, overflow clamps to the largest float
*** of the sign (7F7F FFFF), so no result has exponent FF and no
*** operand should, and underflow gives +0. FMUL drops the low by low
*** partial product.
***
*** In MN1610 code, which has no multiply: 8x8 products come from a
*** table of quarter squares (qsquare.inc). An indexed load costs two
*** register operations, but a skip taken or a shift that may skip
*** costs four, so the table beats shift and add. Alignments go a byte
*** at a time and then a bit, through a jump into an unrolled chain.
***
*** A float is two words, its high word (sign, exponent and the
*** mantissa's top 7 bits) first, as the MN1613 keeps DR0: A and the
*** result in R0:R1, R0 the high word, B the two words X1 points to. An
*** integer is R0, a long R0:R1. Each entry may change R2, X0 and X1
*** and the work words in the zero page; FCMP keeps R0, R1 and X1.
***
*** Firmware at FFP, entered through a jump table in ffp_entry.inc's
*** order, two words a slot, or through the vectors at FFPZ. The
*** fmandel_ffp cast loads it from the SD card as mn1610/ffp.hex.

*** Zero page: vectors, constants, the alignment chains' entries and
*** work words
        loc     FFPZ
        dc      fadd, fsub, fmul, fdiv, fcmp, flti, fltl, fixi, fixl
kQSQ:   dc      QSQ
kEM:    dc      X'7F80'         exponent mask
k8000:  dc      X'8000'
k0080:  dc      X'0080'         an exponent's 1
k3F80:  dc      X'3F80'
k4000:  dc      X'4000'
k7E80:  dc      X'7E80'
k7F7F:  dc      X'7F7F'
k24:    dc      24
k25:    dc      25
k0400:  dc      X'0400'         an exponent's 8
k4080:  dc      X'4080'
k4F00:  dc      X'4F00'         158*128
k4700:  dc      X'4700'         142*128
k0100:  dc      X'0100'
k7F00:  dc      X'7F00'
iZero:  dc      ffp_zero        far branch targets
iClamp: dc      ffp_clamp
iPack:  dc      fmul_pack
iAb:    dc      fmul_ab
kAddEnt:
        dc      fadd_add_0, fadd_add_1, fadd_add_2, fadd_add_3
        dc      fadd_add_4, fadd_add_5, fadd_add_6, fadd_add_7
kSubEnt:
        dc      fadd_sub_0, fadd_sub_1, fadd_sub_2, fadd_sub_3
        dc      fadd_sub_4, fadd_sub_5, fadd_sub_6, fadd_sub_7
vAh:    ds      1               A's high word
vAl:    ds      1               A's low word
vBh:    ds      1               B's high word
vBl:    ds      1               B's low word
vE:     ds      1               an exponent*128
vS:     ds      1               the sign of the result in bit 15
va2:    ds      1               A's mantissa bytes, QSQ added
va1:    ds      1
va0:    ds      1
vQ:     ds      1               a quotient's high byte
vT:     ds      1               a saved X1
vD:     ds      1               a count

        loc     FFP
        b       (*+1)
        dc      fadd
        b       (*+1)
        dc      fsub
        b       (*+1)
        dc      fmul
        b       (*+1)
        dc      fdiv
        b       (*+1)
        dc      fcmp
        b       (*+1)
        dc      flti
        b       (*+1)
        dc      fltl
        b       (*+1)
        dc      fixi
        b       (*+1)
        dc      fixl

*** Results shared by the entries
*** +0
ffp_zero:
        eor     R0, R0
        eor     R1, R1
        ret
*** The largest float of X1's sign, bit 15
ffp_clamp:
        l       R0, k7F7F
        eor     R1, R1
        si      R1, 1           R1=FFFF
        tbit    X1, 0, z        skip if positive
        sbit    R0, 0
        ret

*** A=A-B
fsub:
        l       R2, 0(X1)
        l       X0, 1(X1)
        l       X1, k8000
        eor     R2, X1          B negated
        b       fadd_go
*** A=A+B
*** Mantissas add as 24 bits; a difference keeps a guard byte for what
*** B loses to its alignment, as the high byte of R1, since it may
*** borrow from it and shift it in.
fadd:
        l       R2, 0(X1)
        l       X0, 1(X1)
fadd_go:
        st      R0, vS          A's sign: the result's unless B is larger
        st      R2, vBh
        mv      X1, R0
        eor     X1, R2
        st      X1, vD          bit 15: the signs differ
        rbit    R0, 0           A's magnitude
        rbit    R2, 0           B's magnitude
        c       R0, R2, e       skip if the high words match
        b       fadd_hi
        c       R1, X0, lm      skip if |A|<|B|
        b       fadd_ordered
        b       fadd_swap
fadd_hi:
        c       R0, R2, lm      skip if |A|<|B|
        b       fadd_ordered
fadd_swap:
        eor     R0, R2
        eor     R2, R0
        eor     R0, R2
        eor     R1, X0
        eor     X0, R1
        eor     R1, X0
        l       X1, vBh
        st      X1, vS          B's sign
*** R0:R1=|larger|, R2:X0=|smaller|
fadd_ordered:
        st      R1, vAl
        l       X1, kEM
        mv      R1, R2
        and     R1, X1, nz      the smaller's exponent*128, skip unless 0
        b       fadd_small_zero
        and     X1, R0          the larger's
        st      X1, vE
        s       X1, R1          exponent difference*128
        sl      X1, re
        bswp    X1, X1          X1=the difference
        eor     R1, R1
        mvb     R1, R0
        sbit    R1, 8
        mv      R0, R1          R0=the larger's mantissa, its top 8 bits
        eor     R1, R1
        mvb     R1, R2
        sbit    R1, 8
        mv      R2, R1          R2=the smaller's
        l       R1, vD
        mv      R1, R1, pz      skip unless the signs differ
        b       fadd_sub
*** |A|+|B|, X1=exponent difference
        l       R1, k24
        c       X1, R1, lm      skip if the difference<24
        b       fadd_larger     B is lost: A
        l       R1, vAl         R0:R1=the larger's mantissa
fadd_add_byte:
        si      X1, 8, m        skip if the difference<8
        b       fadd_add_move
        ai      X1, 8
        l       X1, kAddEnt(X1)
        b       0(X1)
fadd_add_move:
        bswp    X0, X0
        bswp    R2, R2
        mvb     R2, X0
        mv      X0, R2
        eor     R2, R2          R2:X0>>=8
        b       fadd_add_byte
fadd_add_7:
        sr      R2, re
        sr      X0
fadd_add_6:
        sr      R2, re
        sr      X0
fadd_add_5:
        sr      R2, re
        sr      X0
fadd_add_4:
        sr      R2, re
        sr      X0
fadd_add_3:
        sr      R2, re
        sr      X0
fadd_add_2:
        sr      R2, re
        sr      X0
fadd_add_1:
        sr      R2, re
        sr      X0
fadd_add_0:
        a       R1, X0, ez      skip unless a carry
        ai      R0, 1
        a       R0, R2
        l       X1, vE
        tbit    R0, 7, nz       skip if the sum carried out of 24 bits
        b       fadd_pack
        sr      R0, re
        sr      R1              one place right
        l       X0, k0080
        a       X1, X0
        l       X0, kEM
        c       X1, X0, lm      skip if the exponent<255
        b       fadd_clamp
*** R0:R1=mantissa, X1=exponent*128, vS=sign
fadd_pack:
        rbit    R0, 8
        a       X1, R0
        l       R0, vS
        tbit    R0, 0, z        skip if positive
        sbit    X1, 0
        mv      R0, X1
        ret
fadd_clamp:
        l       X1, vS
        b       (iClamp)
*** The smaller is 0: the larger, or +0 if it is too
fadd_small_zero:
        l       X1, kEM
        and     X1, R0, nz      skip unless the larger's exponent is 0
        b       (iZero)
        l       R1, vAl
        l       X1, vS
        tbit    X1, 0, z        skip if positive
        sbit    R0, 0
        ret
*** The larger, its mantissa in R0 and vAl
fadd_larger:
        l       R1, vAl
        l       X1, vE
        b       fadd_pack

*** |A|-|B|, X1=exponent difference
fadd_sub:
        l       R1, k25
        c       X1, R1, lm      skip if the difference<25
        b       fadd_larger     B is lost: A
        eor     R1, R1          the guard
fadd_sub_byte:
        si      X1, 8, m        skip if the difference<8
        b       fadd_sub_move
        ai      X1, 8
        l       X1, kSubEnt(X1)
        b       0(X1)
fadd_sub_move:
        bswp    X0, X0
        mv      R1, X0
        bswp    R2, R2
        mvb     R1, R2          the guard: B's low byte
        mvb     R2, X0
        mv      X0, R2
        eor     R2, R2          R2:X0>>=8
        b       fadd_sub_byte
fadd_sub_7:
        sr      R2, re
        sr      X0
        sr      R1
fadd_sub_6:
        sr      R2, re
        sr      X0
        sr      R1
fadd_sub_5:
        sr      R2, re
        sr      X0
        sr      R1
fadd_sub_4:
        sr      R2, re
        sr      X0
        sr      R1
fadd_sub_3:
        sr      R2, re
        sr      X0
        sr      R1
fadd_sub_2:
        sr      R2, re
        sr      X0
        sr      R1
fadd_sub_1:
        sr      R2, re
        sr      X0
        sr      R1
fadd_sub_0:
        eor     X1, X1
        mvb     R1, X1          the guard is a byte
        s       X1, R1, lpz     X1=-guard, skip unless it borrows
        b       fadd_sub_guard
        l       X1, vAl
        s       X1, X0, lpz     skip unless a borrow
        si      R0, 1
        s       R0, R2          R0:X1:R1=the difference
        b       fadd_norm
fadd_sub_guard:
        mv      R1, X1
        l       X1, vAl
        s       X1, X0, lpz     skip unless a borrow
        si      R0, 1
        mv      X1, X1, nz      skip unless the guard's borrow goes on
        si      R0, 1
        si      X1, 1
        s       R0, R2          R0:X1:R1=the difference
*** Normalize R0:X1:R1, R0 the top 8 bits, R1 the guard's
fadd_norm:
        l       X0, vE
        l       R2, k0080
        mv      R0, R0, nz      skip unless the top byte is 0
        b       fadd_norm_byte
fadd_norm_bit:
        tbit    R0, 8, z        skip unless normalized
        b       fadd_norm_done
        sl      R1, re
        sl      X1
        sl      R0              one place left
        s       X0, R2
        b       fadd_norm_bit
fadd_norm_done:
        c       X0, R2, m       skip if the exponent<1
        b       fadd_norm_pack
        b       (iZero)
fadd_norm_pack:
        mv      R1, X1
        mv      X1, X0
        b       fadd_pack
fadd_norm_byte:
        mv      R2, X1
        or      R2, R1, nz      skip unless the difference is 0
        b       (iZero)
        bswp    X1, X1
        mvb     R0, X1
        bswp    R1, R1
        mvb     X1, R1
        eor     R1, R1          a byte left
        l       R2, k0400
        s       X0, R2
        l       R2, k0080
        mv      R0, R0, nz      skip unless the top byte is 0
        b       fadd_norm_byte
        b       fadd_norm_bit

*** A=A*B
*** With A's mantissa bytes a2:a1:a0 and B's b2:b1:b0, the product is
*** a2:a1*b2:b1 + (a2:a1*b0)/2^8 + (a0*b2:b1)/2^8, each of the last two
*** truncated: a2*b2*2^16 + (a2*b1+a1*b2)*2^8 + a1*b1 + a2*b0 + a0*b2 +
*** (a1*b0)/2^8 + (a0*b1)/2^8, eight products from quarter squares, or
*** five for a square. They sum into R0:R1 a byte at a time: the first
*** a byte left, then the next two, and all a byte left again.
fmul:
        l       R2, 0(X1)
        l       X0, 1(X1)
        c       R0, R2, e       skip if the high words match
        b       (iAb)
        c       R1, X0, e       skip if the low words do too
        b       (iAb)
*** A*A: a2*a2*2^16 + 2*a2*a1*2^8 + a1*a1 + 2*a2*a0 + 2*(a1*a0/2^8)
        st      R1, vAl
        l       X1, kEM
        and     X1, R0, nz      the exponent*128, skip unless 0
        b       (iZero)
        a       X1, X1
        st      X1, vE          the sum of the exponents*128
        l       X0, kQSQ
        eor     R2, R2
        mvb     R2, R0
        sbit    R2, 8           R2=a2
        mv      X1, R2
        a       X1, X0
        st      X1, va2
        a       X1, R2
        l       X1, 0(X1)       a2*a2
        bswp    R1, X1
        eor     R0, R0
        mvb     R0, R1
        eor     X1, X1
        mvb     R1, X1          R0:R1=a2*a2*2^8
        l       X0, vAl
        bswp    X0, X0
        eor     R2, R2
        mvb     R2, X0          R2=a1
        l       X0, va2
        mv      X1, X0
        a       X0, R2          a2+a1
        s       X1, R2          a2-a1
        l       X0, 0(X0)
        l       X1, 0(X1)
        s       X0, X1          X0=a2*a1
        a       R1, X0, ez      skip unless a carry
        ai      R0, 1
        a       R1, X0, ez      skip unless a carry
        ai      R0, 1
        bswp    R0, R0
        bswp    R1, R1
        mvb     R0, R1
        eor     X1, X1
        mvb     R1, X1          R0:R1<<=8
        l       X0, kQSQ
        a       X0, R2
        st      X0, va1
        a       X0, R2
        l       X0, 0(X0)       a1*a1
        a       R1, X0, ez      skip unless a carry
        ai      R0, 1
        l       X0, vAl
        eor     R2, R2
        mvb     R2, X0          R2=a0
        l       X0, va2
        mv      X1, X0
        a       X0, R2          a2+a0
        s       X1, R2          a2-a0
        l       X0, 0(X0)
        l       X1, 0(X1)
        s       X0, X1          X0=a2*a0
        a       R1, X0, ez      skip unless a carry
        ai      R0, 1
        a       R1, X0, ez      skip unless a carry
        ai      R0, 1
        l       X0, va1
        mv      X1, X0
        a       X0, R2          a1+a0
        s       X1, R2          a1-a0
        l       X0, 0(X0)
        l       X1, 0(X1)
        s       X0, X1          X0=a1*a0
        bswp    X0, X0
        eor     X1, X1
        mvb     X1, X0          X1=a1*a0/2^8
        a       R1, X1, ez      skip unless a carry
        ai      R0, 1
        a       R1, X1, ez      skip unless a carry
        ai      R0, 1
*** R0:R1=the product of the mantissas, vE=the sum of the exponents*128:
*** the exponent is that-126 for a product from 2^31, else that-127 and
*** the product one place left. A square is positive.
fmul_pack_sq:
        l       X0, vE
        mv      R0, R0, m       skip if the product is from 2^31
        b       fmul_pack_sq_30
        l       R2, k3F80
        s       X0, R2, lpz     X0=(exponent-1)*128, skip unless below 1
        b       (iZero)
        l       R2, k7E80
        c       X0, R2, lmz     skip unless the exponent is above 254
        b       fmul_clamp_sq
        bswp    R2, R0
        eor     X1, X1
        mvb     X1, R2          X1=the mantissa's top 8 bits
        a       X0, X1          the exponent*128 and the top 7 bits
        bswp    R1, R1
        mvb     R2, R1
        mv      R1, R2          the low 16 bits
        mv      R0, X0
        ret
fmul_pack_sq_30:
        sl      R1, re
        sl      R0              one place left
        l       R2, k4000
        s       X0, R2, lpz     X0=(exponent-1)*128, skip unless below 1
        b       (iZero)
        l       R2, k7E80
        c       X0, R2, lmz     skip unless the exponent is above 254
        b       fmul_clamp_sq
        bswp    R2, R0
        eor     X1, X1
        mvb     X1, R2          X1=the mantissa's top 8 bits
        a       X0, X1          the exponent*128 and the top 7 bits
        bswp    R1, R1
        mvb     R2, R1
        mv      R1, R2          the low 16 bits
        mv      R0, X0
        ret
fmul_pack:
        l       X0, vE
        mv      R0, R0, m       skip if the product is from 2^31
        b       fmul_pack_30
        l       R2, k3F80
        s       X0, R2, lpz     X0=(exponent-1)*128, skip unless below 1
        b       (iZero)
        l       R2, k7E80
        c       X0, R2, lmz     skip unless the exponent is above 254
        b       fmul_clamp
        bswp    R2, R0
        eor     X1, X1
        mvb     X1, R2          X1=the mantissa's top 8 bits
        a       X0, X1          the exponent*128 and the top 7 bits
        bswp    R1, R1
        mvb     R2, R1
        mv      R1, R2          the low 16 bits
        l       R2, vS
        mv      R0, X0
        tbit    R2, 0, z        skip if positive
        sbit    R0, 0
        ret
fmul_pack_30:
        sl      R1, re
        sl      R0              one place left
        l       R2, k4000
        s       X0, R2, lpz     X0=(exponent-1)*128, skip unless below 1
        b       (iZero)
        l       R2, k7E80
        c       X0, R2, lmz     skip unless the exponent is above 254
        b       fmul_clamp
        bswp    R2, R0
        eor     X1, X1
        mvb     X1, R2          X1=the mantissa's top 8 bits
        a       X0, X1          the exponent*128 and the top 7 bits
        bswp    R1, R1
        mvb     R2, R1
        mv      R1, R2          the low 16 bits
        l       R2, vS
        mv      R0, X0
        tbit    R2, 0, z        skip if positive
        sbit    R0, 0
        ret
fmul_clamp_sq:
        eor     X1, X1          positive
        b       (iClamp)
fmul_clamp:
        l       X1, vS
        b       (iClamp)

*** A*B
fmul_ab:
        st      R1, vAl
        st      R2, vBh
        st      X0, vBl
        l       X1, kEM
        and     X1, R2, nz      B's exponent*128, skip unless 0
        b       (iZero)
        eor     R2, R0
        st      R2, vS          bit 15: the product's sign
        l       R2, kEM
        and     R2, R0, nz      A's exponent*128, skip unless 0
        b       (iZero)
        a       R2, X1
        st      R2, vE          the sum of the exponents*128
        l       R2, kQSQ
        eor     X1, X1
        mvb     X1, R0
        sbit    X1, 8           a2
        a       X1, R2
        st      X1, va2
        bswp    X1, R1
        eor     X0, X0
        mvb     X0, X1          a1
        a       X0, R2
        st      X0, va1
        eor     X0, X0
        mvb     X0, R1          a0
        a       X0, R2
        st      X0, va0
        l       X0, vBh
        eor     R2, R2
        mvb     R2, X0
        sbit    R2, 8           R2=b2
        l       X0, va2
        mv      X1, X0
        a       X0, R2          a2+b2
        s       X1, R2          a2-b2
        l       X0, 0(X0)
        l       X1, 0(X1)
        s       X0, X1          X0=a2*b2
        bswp    R1, X0
        eor     R0, R0
        mvb     R0, R1
        eor     X1, X1
        mvb     R1, X1          R0:R1=a2*b2*2^8
        l       X0, va1
        mv      X1, X0
        a       X0, R2          a1+b2
        s       X1, R2          a1-b2
        l       X0, 0(X0)
        l       X1, 0(X1)
        s       X0, X1          X0=a1*b2
        a       R1, X0, ez      skip unless a carry
        ai      R0, 1
        l       X0, vBl
        bswp    X0, X0
        eor     R2, R2
        mvb     R2, X0          R2=b1
        l       X0, va2
        mv      X1, X0
        a       X0, R2          a2+b1
        s       X1, R2          a2-b1
        l       X0, 0(X0)
        l       X1, 0(X1)
        s       X0, X1          X0=a2*b1
        a       R1, X0, ez      skip unless a carry
        ai      R0, 1
        bswp    R0, R0
        bswp    R1, R1
        mvb     R0, R1
        eor     X1, X1
        mvb     R1, X1          R0:R1<<=8
        l       X0, va1
        mv      X1, X0
        a       X0, R2          a1+b1
        s       X1, R2          a1-b1
        l       X0, 0(X0)
        l       X1, 0(X1)
        s       X0, X1          X0=a1*b1
        a       R1, X0, ez      skip unless a carry
        ai      R0, 1
        l       X0, va0
        mv      X1, X0
        a       X0, R2          a0+b1
        s       X1, R2          a0-b1
        l       X0, 0(X0)
        l       X1, 0(X1)
        s       X0, X1          X0=a0*b1
        bswp    X0, X0
        eor     X1, X1
        mvb     X1, X0          X1=a0*b1/2^8
        a       R1, X1, ez      skip unless a carry
        ai      R0, 1
        l       X0, vBl
        eor     R2, R2
        mvb     R2, X0          R2=b0
        l       X0, va2
        mv      X1, X0
        a       X0, R2          a2+b0
        s       X1, R2          a2-b0
        l       X0, 0(X0)
        l       X1, 0(X1)
        s       X0, X1          X0=a2*b0
        a       R1, X0, ez      skip unless a carry
        ai      R0, 1
        l       X0, va1
        mv      X1, X0
        a       X0, R2          a1+b0
        s       X1, R2          a1-b0
        l       X0, 0(X0)
        l       X1, 0(X1)
        s       X0, X1          X0=a1*b0
        bswp    X0, X0
        eor     X1, X1
        mvb     X1, X0          X1=a1*b0/2^8
        a       R1, X1, ez      skip unless a carry
        ai      R0, 1
        l       X0, vBh
        eor     R2, R2
        mvb     R2, X0
        sbit    R2, 8           R2=b2
        l       X0, va0
        mv      X1, X0
        a       X0, R2          a0+b2
        s       X1, R2          a0-b2
        l       X0, 0(X0)
        l       X1, 0(X1)
        s       X0, X1          X0=a0*b2
        a       R1, X0, ez      skip unless a carry
        ai      R0, 1
        b       (iPack)

*** A=A/B
*** The quotient of the mantissas, A's doubled if it is below B's so
*** that the quotient is from 2^23, one bit a step, restoring: its high
*** byte to vQ, then its low 16 bits in X1. A bit set in X1 counts the
*** steps: it carries out when the chunk is done.
fdiv:
        l       R2, 0(X1)
        l       X0, 1(X1)
        mv      X1, R0
        eor     X1, R2
        st      X1, vS          bit 15: the quotient's sign
        st      X0, vBl
        l       X1, kEM
        and     X1, R2, nz      B's exponent*128, skip unless 0
        b       fdiv_clamp      by 0: the largest
        l       X0, kEM
        s       X0, X1          255-B's exponent, *128
        l       X1, kEM
        and     X1, R0, nz      A's exponent*128, skip unless 0
        b       (iZero)
        a       X1, X0
        st      X1, vE          A's-B's+255, *128
        l       X0, vBl
        eor     X1, X1
        mvb     X1, R0
        sbit    X1, 8
        mv      R0, X1          R0:R1=A's mantissa
        eor     X1, X1
        mvb     X1, R2
        sbit    X1, 8
        mv      R2, X1          R2:X0=B's
        c       R0, R2, e       skip if the high parts match
        b       fdiv_high
        c       R1, X0, lm      skip if A's<B's
        b       fdiv_divide
        b       fdiv_double
fdiv_high:
        c       R0, R2, lm      skip if A's<B's
        b       fdiv_divide
fdiv_double:
        sl      R1, re
        sl      R0              A's mantissa doubled
        st      X0, vBl
        l       X1, vE
        l       X0, k0080
        s       X1, X0
        st      X1, vE          the exponent one less
        l       X0, vBl
fdiv_divide:
        eor     X1, X1
        si      X1, 1
        st      X1, vD          the first chunk: -1
        l       X1, k0100       8 steps
fdiv_step:
        c       R0, R2, e       skip if the high parts match
        b       fdiv_step_high
        c       R1, X0, lpz     skip unless the remainder<B's
        b       fdiv_zero_bit
        b       fdiv_one_bit
fdiv_step_high:
        c       R0, R2, lp      skip unless the remainder<B's
        b       fdiv_zero_bit
fdiv_one_bit:
        s       R1, X0, lpz     skip unless a borrow
        si      R0, 1
        s       R0, R2          E=1: no borrow
        sl      X1, enz         the bit in, skip if the chunk is done
        b       fdiv_next
        b       fdiv_chunk
fdiv_zero_bit:
        sl      X1, re, enz     the bit in, skip if the chunk is done
        b       fdiv_next
fdiv_chunk:
        ims     vD              skip if it was the first
        b       fdiv_pack
        st      X1, vQ          the quotient's high byte
        eor     X1, X1
        ai      X1, 1           X1=1: 16 steps
fdiv_next:
        sl      R1, re
        sl      R0              the remainder doubled
        b       fdiv_step
*** vQ:X1=the quotient's mantissa, vE=(exponent+128)*128
fdiv_pack:
        l       X0, vE
        l       R2, k4080
        s       X0, R2, lpz     X0=(exponent-1)*128, skip unless below 1
        b       (iZero)
        l       R2, k7E80
        c       X0, R2, lmz     skip unless the exponent is above 254
        b       fdiv_clamp
        l       R2, vQ
        a       X0, R2          the exponent*128 and the top 7 bits
        mv      R1, X1
        l       X1, vS
        mv      R0, X0
        tbit    X1, 0, z        skip if positive
        sbit    R0, 0
        ret
fdiv_clamp:
        l       X1, vS
        b       (iClamp)

*** R2=-1, 0 or 1 as A<B, A=B or A>B; keeps R0, R1 and X1
fcmp:
        st      R0, vAh
        st      R1, vAl
        st      X1, vT
        l       R2, 0(X1)
        l       X0, 1(X1)
        l       X1, kEM
        and     X1, R0, z       skip if A's exponent is 0
        b       fcmp_b
        eor     R0, R0
        eor     R1, R1          A=+0
fcmp_b:
        l       X1, kEM
        and     X1, R2, z       skip if B's exponent is 0
        b       fcmp_signs
        eor     R2, R2
        eor     X0, X0          B=+0
fcmp_signs:
        mv      X1, R0
        eor     X1, R2, pz      skip if the signs match
        b       fcmp_differ
        c       R0, R2, e       skip if the high words match
        b       fcmp_high
        c       R1, X0, e       skip if the low words match
        b       fcmp_low
        eor     R2, R2          A=B
        b       fcmp_return
fcmp_high:
        c       R0, R2, lp      skip if |A|>|B|
        b       fcmp_less
        b       fcmp_more
fcmp_low:
        c       R1, X0, lp      skip if |A|>|B|
        b       fcmp_less
fcmp_more:
        eor     R2, R2
        ai      R2, 1           A is larger
        b       fcmp_sign
fcmp_less:
        eor     R2, R2
        si      R2, 1           A is smaller
fcmp_sign:
        mv      R0, R0, pz      skip if positive
        b       fcmp_negate
        b       fcmp_return
fcmp_negate:
        eor     X0, X0
        s       X0, R2
        mv      R2, X0
        b       fcmp_return
fcmp_differ:
        eor     R2, R2
        mv      R0, R0, m       skip if A is negative
        ai      R2, 2
        si      R2, 1           A>B: 1, A<B: -1
fcmp_return:
        l       R0, vAh
        l       R1, vAl
        l       X1, vT
        ret

*** A=float(R0)
flti:
        mv      R1, R0
        eor     R0, R0
        tbit    R1, 0, z        skip if positive
        si      R0, 1           R0:R1=R0, sign extended
*** A=float(R0:R1)
fltl:
        st      R0, vS          the sign in bit 15
        mv      R0, R0, pz      skip if positive
        b       fltl_negate
fltl_abs:
        l       X0, k4F00       158*128
        l       R2, k0400
        mv      R0, R0, z       skip if the high word is 0
        b       fltl_byte
        mv      R1, R1, nz      skip unless the low word is 0 too
        b       (iZero)
        mv      R0, R1
        eor     R1, R1          16 places left
        s       X0, R2
        s       X0, R2
fltl_byte:
        l       X1, k0100
fltl_byte_loop:
        c       R0, X1, lm      skip if the high byte is 0
        b       fltl_bit_init
        bswp    R0, R0
        bswp    R1, R1
        mvb     R0, R1
        mvb     R1, X1          a byte left
        s       X0, R2
        b       fltl_byte_loop
fltl_bit_init:
        l       R2, k0080
fltl_bit:
        mv      R0, R0, pz      skip unless normalized
        b       fltl_pack
        sl      R1, re
        sl      R0              one place left
        s       X0, R2
        b       fltl_bit
*** R0:R1=the mantissa from 2^31, X0=the exponent*128, vS=the sign
fltl_pack:
        bswp    R2, R0
        eor     X1, X1
        mvb     X1, R2
        rbit    X1, 8           the top 7 bits
        a       X0, X1
        bswp    R1, R1
        mvb     R2, R1
        mv      R1, R2          the low 16 bits
        l       X1, vS
        mv      R0, X0
        tbit    X1, 0, z        skip if positive
        sbit    R0, 0
        ret
fltl_negate:
        eor     R2, R2
        s       R2, R1
        mv      R1, R2
        eor     R2, R2
        s       R2, R0
        mv      R0, R2
        mv      R1, R1, z       skip if the low word is 0
        si      R0, 1           R0:R1=-R0:R1
        b       fltl_abs

*** R0=int(A), truncated, clamped to the 16-bit range
fixi:
        st      R0, vS
        l       X1, kEM
        and     X1, R0          the exponent*128
        l       R2, k3F80
        c       X1, R2, lm      skip if below 1
        b       fixi_1
        eor     R0, R0
        ret
fixi_1:
        l       R2, k4700
        c       X1, R2, lm      skip if below 2^15
        b       fixi_clamp
        s       R2, X1
        sl      R2, re
        bswp    R2, R2          R2=142-exponent, 1 to 15 places right
        eor     X0, X0
        mvb     X0, R0
        sbit    X0, 8
        bswp    R0, X0
        bswp    R1, R1
        mvb     R0, R1          R0=the mantissa's top 16 bits
        si      R2, 8, m        skip if less than 8 places
        b       fixi_byte
        ai      R2, 8
        b       fixi_bit
fixi_byte:
        bswp    X0, R0
        eor     R0, R0
        mvb     R0, X0          a byte right
        mv      R2, R2, nz      skip unless no more places
        b       fixi_sign
fixi_bit:
        sr      R0, re
        si      R2, 1, z        skip if no more places
        b       fixi_bit
fixi_sign:
        l       X1, vS
        tbit    X1, 0, nz       skip if negative
        ret
        eor     X0, X0
        s       X0, R0
        mv      R0, X0
        ret
fixi_clamp:
        l       R0, vS
        tbit    R0, 0, z        skip if positive
        b       fixi_clamp_minus
        l       R0, k8000
        si      R0, 1           X'7FFF'
        ret
fixi_clamp_minus:
        l       R0, k8000
        ret

*** R0:R1=int(A), truncated, clamped to the 32-bit range
fixl:
        st      R0, vS
        l       X1, kEM
        and     X1, R0          the exponent*128
        l       R2, k3F80
        c       X1, R2, lm      skip if below 1
        b       fixl_1
        b       (iZero)
fixl_1:
        l       R2, k4F00
        c       X1, R2, lm      skip if below 2^31
        b       fixl_clamp
        s       R2, X1
        sl      R2, re
        bswp    R2, R2          R2=158-exponent, 1 to 31 places right
        eor     X0, X0
        mvb     X0, R0
        sbit    X0, 8
        bswp    R0, X0
        bswp    R1, R1
        mvb     R0, R1
        eor     X0, X0
        mvb     R1, X0          R0:R1=the mantissa from 2^31
fixl_bytes:
        si      R2, 8, m        skip if less than 8 places
        b       fixl_byte
        ai      R2, 8
        mv      R2, R2, nz      skip unless no more places
        b       fixl_sign
fixl_bit:
        sr      R0, re
        sr      R1
        si      R2, 1, z        skip if no more places
        b       fixl_bit
        b       fixl_sign
fixl_byte:
        bswp    X0, R0
        eor     R0, R0
        mvb     R0, X0
        bswp    R1, R1
        mvb     X0, R1
        mv      R1, X0          a byte right
        b       fixl_bytes
fixl_sign:
        l       X1, vS
        tbit    X1, 0, nz       skip if negative
        ret
        eor     X0, X0
        s       X0, R1
        mv      R1, X0
        eor     X0, X0
        s       X0, R0
        mv      R0, X0
        mv      R1, R1, z       skip if the low word is 0
        si      R0, 1           R0:R1=-R0:R1
        ret
fixl_clamp:
        l       R0, vS
        tbit    R0, 0, z        skip if positive
        b       fixl_clamp_minus
        l       R0, k8000
        si      R0, 1
        eor     R1, R1
        si      R1, 1           X'7FFFFFFF'
        ret
fixl_clamp_minus:
        l       R0, k8000
        eor     R1, R1
        ret

*** Quarter squares
        include "qsquare.inc"
