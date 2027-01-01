#!/usr/bin/env python3
"""Print what every arith_ffp sample must: arith_ffp.golden.

The results come from exact fractions, truncated to a float as
docs/samples.md says our fast floating point does, not from any of the
libraries. Floats are the hex of their IEEE single bits."""
from fractions import Fraction

MAX = 0x7F7FFFFF

# Chosen so that every library gives the exact result truncated, which
# needs care where they drop low bits early: mul() checks the products,
# and `make check` the sums.
CASES = """
3FC00000 + 40100000     1.5 + 2.25
3FC00000 + C0100000     1.5 + -2.25
BFC00000 + C0100000
40100000 + BFC00000
3FC00000 + BFC00000     equal and opposite: +0
00000000 + C0100000
C0100000 + 00000000
80000000 + 80000000     -0 + -0: +0
3FFFFFFF + 3F800001     a carry out
3F800000 + 3B808081     aligned by 8 bits
3F800000 + 37808081     by 16
3F800000 + 33800000     by 24: too small to count
3F800000 + 3C7FFFFF     by 7
4640E6B7 + 42F6E979     12345.678 + 123.456
4640E6B7 + C2F6E979
3F800001 + BF800000     all but the last bit cancel
7F7FFFFF + 7F7FFFFF     overflow
FF7FFFFF + FF000000
00800001 + 80800000     underflow
3FC00000 - 40100000
40100000 - 3FC00000
BFC00000 - 40100000
40490FDB - 402DF854     pi - e
3F800000 - 34000000     aligned by 23
3F800000 - 3BFFFF00
3F808000 - 3F800001     7 bits cancel
40490FDB - 40490FDB
00000000 - 3FC00000
7F7FFFFF - FF7FFFFF
3FC00000 * 40200000     1.5 * 2.5
3FC00000 * C0200000
BFC00000 * C0200000
40490FDB * 402DF854
40490FDB * 40490FDB     a square
C0490FDB * C0490FDB
3F8000FF * 3F80FF01     the low bytes count
4640E6B7 * C2F6E97A
3FFFFE00 * 3FFFFE00
00000000 * C0200000
C0200000 * 80000000
7F000000 * 3FFFFFFF     just in range
7F000000 * 40000000     overflow
7F000000 * C0000000
00800000 * 3F800000     just in range
80800000 * 3F000000     underflow
40F00000 / 40200000     7.5 / 2.5
3F800000 / 40400000     1 / 3
BF800000 / 40400000
C0400000 / BF800000
40490FDB / 402DF854
402DF854 / 40490FDB
4640E6B7 / C2F6E979
40490FDB / 40490FDB
3F800000 / 3FFFFFFF
00000000 / C0400000
3F800000 / 00000000     by zero: the largest
BF800000 / 00000000
00000000 / 00000000
7F000000 / 3F000000     overflow
7F000000 / BF000000
00800000 / 3F800000     just in range
00800000 / C0000000     underflow
3FC00000 ? 40200000
40200000 ? 3FC00000
40200000 ? 40200000
C0200000 ? BFC00000
BFC00000 ? C0200000
C0200000 ? C0200000
BFC00000 ? 3FC00000
3FC00000 ? BFC00000
00000000 ? 80000000     0 = -0
00000000 ? BFC00000
00000000 ? 3FC00000
3F808000 ? 3F807FFF     the low words decide
BF808000 ? BF807FFF
float 0000
float 0001
float FFFF              -1
float 012C              300
float 7FFF
float 8000              -32768
float 3039              12345
float 00000000
float 00000001
float FFFFFFFF
float 075BCD15          123456789
float F8A432EB          -123456789
float 7FFFFFFF
float 80000000
float 00012345
float FFFF0000
int 00000000
int 3F7FFFFF            just below 1
int 40200000            2.5
int C0200000
int 46FFFFFF            just below 32768
int 47000000
int 4640E6B7            12345.678
int C7000000            -32768
int C7800000
long 3F7FFFFF
long 40200000
long C0200000
long 4CEB79A3           123456792
long CCEB79A3
long 478000FF           65537.99
long C640E6B7
long 4EFFFFFF
long 4F000000           2^31
long CF000000
long CF800000
"""


def value(bits):
    """The number a float's bits mean; exponent 0 is zero."""
    e = bits >> 23 & 0xFF
    assert e != 0xFF
    if e == 0:
        return Fraction(0)
    v = (bits & 0x7FFFFF | 0x800000) * Fraction(2) ** (e - 150)
    return -v if bits >> 31 else v


def bits(v):
    """v as a float: truncated, +0 for zero and underflow, clamped."""
    s, v = (1 << 31 if v < 0 else 0), abs(v)
    if v < Fraction(2) ** -126:
        return 0
    e = v.numerator.bit_length() - v.denominator.bit_length()
    if v < Fraction(2) ** e:
        e -= 1
    if e > 127:
        return s | MAX
    return s | e + 127 << 23 | int(v * Fraction(2) ** (23 - e)) & 0x7FFFFF


def mul(a, b):
    """a*b, asserting that the libraries' product has the same bits: with
    the mantissas split into high and low bits, 8 low ones or the Z8000's
    9, they drop low by low and truncate high by low."""
    v = value(a) * value(b)
    ma, mb = ((x & 0x7FFFFF | 0x800000) for x in (a, b))
    for n in (8, 9) if v else ():
        (a1, a0), (b1, b0) = divmod(ma, 1 << n), divmod(mb, 1 << n)
        low = (a1 * b1 + (a1 * b0 >> n) + (a0 * b1 >> n)) << 2 * n
        assert bits(v) == bits(v * Fraction(low, ma * mb)), (hex(a), hex(b))
    return v


def signed(n, size):
    return n - (1 << size) if n >> size - 1 else n


def clamp(v, size):
    """v as an integer, truncated toward zero and clamped."""
    return max(-1 << size - 1, min((1 << size - 1) - 1, int(v))) % (1 << size)


def line(case):
    f = case.split()
    if f[0] == 'float':
        return 'float %s = %08X' % (f[1], bits(Fraction(
            signed(int(f[1], 16), 4 * len(f[1])))))
    if f[0] == 'int':
        return 'int %s = %04X' % (f[1], clamp(value(int(f[1], 16)), 16))
    if f[0] == 'long':
        return 'long %s = %08X' % (f[1], clamp(value(int(f[1], 16)), 32))
    a, op, b = int(f[0], 16), f[1], int(f[2], 16)
    x, y = value(a), value(b)
    if op == '?':
        return '%08X %s %08X' % (a, '<' if x < y else '>' if x > y else '=', b)
    if op == '/' and y == 0:
        r = (a ^ b) & 1 << 31 | MAX
    else:
        r = bits(x + y if op == '+' else x - y if op == '-' else
                 mul(a, b) if op == '*' else x / y)
    return '%08X %s %08X = %08X' % (a, op, b, r)


if __name__ == '__main__':
    for case in CASES.strip().split('\n'):
        print(line(case))
