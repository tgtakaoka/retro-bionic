#include <stdio.h>
#include "ffp.hpp"

// fmandel.cpp on our own fast floating point, in the order of the
// fmandel_ffp samples.
int main() {
    for (int y = -12; y <= 12; ++y) {
        for (int x = -49; x <= 29; ++x) {
            const auto ca = fmul(flti(x), 0x3D3B98C8);  // 0.0458
            const auto cb = fmul(flti(y), 0x3DAAA8EB);  // 0.08333
            auto a = ca;
            auto b = cb;
            int i = 0;
            do {
                const auto t = fadd(fsub(fmul(a, a), fmul(b, b)), ca);
                b = fmul(a, b);
                b = fadd(fadd(b, b), cb);
                a = t;
                if (fcmp(fadd(fmul(a, a), fmul(b, b)), 0x40800000) > 0)  // 4.0
                    break;
                ++i;
            } while (i < 16);
            putchar(i < 10 ? i + '0' : (i < 16 ? i - 10 + 'A' : ' '));
        }
        printf("\n");
    }
    return 0;
}

// Local Variables:
// mode: c++
// c-basic-offset: 4
// tab-width: 4
// End:
// vim: set ft=cpp et ts=4 sw=4:
