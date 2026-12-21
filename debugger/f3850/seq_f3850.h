#ifndef __SEQ_F3850_H__
#define __SEQ_F3850_H__

#include "seq.h"

namespace debugger {
namespace f3850 {

struct SeqF3850 final : Seq<SeqF3850, uint8_t, 32> {
    constexpr SeqF3850 &li(uint8_t v) { return put({0x20, v}); }
    constexpr SeqF3850 &st() { return put(0x17); }  // (DC)<-A

    // |r| is 0-15: R0-R8, J, HU, HL, KU, KL, QU, QL
    constexpr SeqF3850 &lrA(uint8_t r) {
        return put(r < 12 ? 0x40 | r : r - 12);
    }
    constexpr SeqF3850 &lrJA() { return put(0x59); }
    constexpr SeqF3850 &lrJW() { return put(0x1E); }
    constexpr SeqF3850 &lrWJ() { return put(0x1D); }

    constexpr SeqF3850 &lrAIs() { return put(0x0A); }
    constexpr SeqF3850 &lisu(uint8_t isu) { return put(0x60 | isu); }
    constexpr SeqF3850 &lisl(uint8_t isl) { return put(0x68 | isl); }
    constexpr SeqF3850 &lrAS() { return put(0x4C); }  // from the register at IS
    constexpr SeqF3850 &lrSA() { return put(0x5C); }  // to the register at IS

    constexpr SeqF3850 &ins(uint8_t port) { return put(0xA0 | port); }
    constexpr SeqF3850 &outs(uint8_t port) { return put(0xB0 | port); }
};

}  // namespace f3850
}  // namespace debugger
#endif

// Local Variables:
// mode: c++
// c-basic-offset: 4
// tab-width: 4
// End:
// vim: set ft=cpp et ts=4 sw=4:
