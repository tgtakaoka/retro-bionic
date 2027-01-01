#ifndef __FFP_HPP__
#define __FFP_HPP__

#include <stdint.h>

// Our own fast floating point, which each samples/<cpu>/ffp.asm
// follows. A float is the 32 bits of an IEEE single, but results are
// truncated, an exponent of 0 is zero whatever the mantissa, and no
// operand or result has the exponent 255: an overflow gives the largest
// float of the sign, a zero result and an underflow +0.

constexpr uint32_t FFP_SIGN = UINT32_C(0x80000000);
constexpr uint32_t FFP_MAX = UINT32_C(0x7F7FFFFF);

inline int fexp(const uint32_t a) {
    return (a >> 23) & 0xFF;
}

// The 24-bit mantissa, with its hidden bit.
inline uint32_t fmant(const uint32_t a) {
    return (a & 0x7FFFFF) | 0x800000;
}

// A float of |sign|, |exp| and the high 24 bits of |mant|, bit 31 the
// hidden one.
inline uint32_t fpack(const uint32_t sign, const int exp, const uint32_t mant) {
    if (exp <= 0)
        return 0;
    if (exp >= 255)
        return sign | FFP_MAX;
    return sign | (uint32_t(exp) << 23) | ((mant >> 8) & 0x7FFFFF);
}

// The same for a |mant| that isn't normalized yet.
inline uint32_t fnorm(const uint32_t sign, int exp, uint32_t mant) {
    if (mant == 0)
        return 0;
    while ((mant & FFP_SIGN) == 0) {
        mant <<= 1;
        --exp;
    }
    return fpack(sign, exp, mant);
}

// Mantissas add as 32 bits, the low byte a guard for what the smaller
// operand loses to its alignment.
inline uint32_t fadd(uint32_t a, uint32_t b) {
    if ((a & ~FFP_SIGN) < (b & ~FFP_SIGN)) {
        const auto t = a;
        a = b;
        b = t;
    }
    if (fexp(a) == 0)
        return 0;
    const auto shift = fexp(a) - fexp(b);
    if (fexp(b) == 0 || shift >= 25)
        return a;
    const auto sign = a & FFP_SIGN;
    const auto ma = fmant(a) << 8;
    const auto mb = (fmant(b) << 8) >> shift;
    if ((a ^ b) & FFP_SIGN)
        return fnorm(sign, fexp(a), ma - mb);
    const auto sum = ma + mb;
    if (sum < ma)  // a carry out
        return fpack(sign, fexp(a) + 1, (sum >> 1) | FFP_SIGN);
    return fpack(sign, fexp(a), sum);
}

inline uint32_t fsub(const uint32_t a, const uint32_t b) {
    return fadd(a, b ^ FFP_SIGN);
}

// Of the mantissas' 16 high and 8 low bits, high by low is truncated
// and low by low dropped. The Z8000's 15 and 9 bits may change the last
// bit of the result.
inline uint32_t fmul(const uint32_t a, const uint32_t b) {
    if (fexp(a) == 0 || fexp(b) == 0)
        return 0;
    const auto ah = fmant(a) >> 8, al = fmant(a) & 0xFF;
    const auto bh = fmant(b) >> 8, bl = fmant(b) & 0xFF;
    const auto product = ah * bh + ((ah * bl) >> 8) + ((al * bh) >> 8);
    return fnorm((a ^ b) & FFP_SIGN, fexp(a) + fexp(b) - 126, product);
}

// Restoring division, a quotient bit a step. Dividing by zero gives the
// largest float, 0/0 too.
inline uint32_t fdiv(const uint32_t a, const uint32_t b) {
    const auto sign = (a ^ b) & FFP_SIGN;
    if (fexp(b) == 0)
        return sign | FFP_MAX;
    if (fexp(a) == 0)
        return 0;
    auto exp = fexp(a) - fexp(b) + 127;
    auto remainder = fmant(a);
    const auto divisor = fmant(b);
    if (remainder < divisor) {
        remainder <<= 1;
        --exp;
    }
    uint32_t quotient = 0;
    for (int i = 0; i < 24; ++i) {
        quotient <<= 1;
        if (remainder >= divisor) {
            remainder -= divisor;
            quotient |= 1;
        }
        remainder <<= 1;
    }
    return fpack(sign, exp, quotient << 8);
}

// Negative, 0 or positive as a is less than, equal to or greater than b.
inline int fcmp(const uint32_t a, const uint32_t b) {
    const auto key = [](const uint32_t v) {
        if (fexp(v) == 0)
            return INT32_C(0);
        const auto magnitude = int32_t(v & ~FFP_SIGN);
        return (v & FFP_SIGN) ? -magnitude : magnitude;
    };
    return (key(a) > key(b)) - (key(a) < key(b));
}

inline uint32_t fltl(const int32_t v) {
    if (v < 0)
        return fnorm(FFP_SIGN, 158, -uint32_t(v));
    return fnorm(0, 158, v);
}

inline uint32_t flti(const int16_t v) {
    return fltl(v);
}

// Truncated toward zero; out of range gives the nearest integer.
inline int32_t fixl(const uint32_t a) {
    const auto shift = 158 - fexp(a);
    if (shift <= 0)
        return (a & FFP_SIGN) ? INT32_MIN : INT32_MAX;
    if (shift >= 32)
        return 0;
    const auto v = int32_t((fmant(a) << 8) >> shift);
    return (a & FFP_SIGN) ? -v : v;
}

inline int16_t fixi(const uint32_t a) {
    const auto v = fixl(a);
    return v < INT16_MIN ? INT16_MIN : v > INT16_MAX ? INT16_MAX : v;
}

#endif

// Local Variables:
// mode: c++
// c-basic-offset: 4
// tab-width: 4
// End:
// vim: set ft=cpp et ts=4 sw=4:
