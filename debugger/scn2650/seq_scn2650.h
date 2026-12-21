#ifndef __SEQ_SCN2650_H__
#define __SEQ_SCN2650_H__

#include "seq.h"

namespace debugger {
namespace scn2650 {

struct SeqScn2650 final : Seq<SeqScn2650, uint8_t, 16> {
    // LODI,Rn v
    constexpr SeqScn2650 &lodi(uint8_t n, uint8_t v) {
        return put({uint8_t(0x04 | n), v});
    }
    // STRR,Rn $
    constexpr SeqScn2650 &strr(uint8_t n) {
        return put({uint8_t(0xC8 | n), 0x00});
    }

    constexpr SeqScn2650 &spsu() { return put(0x12); }
    constexpr SeqScn2650 &spsl() { return put(0x13); }
    constexpr SeqScn2650 &lpsu() { return put(0x92); }
    constexpr SeqScn2650 &ppsu(uint8_t bits) { return put({0x76, bits}); }
    constexpr SeqScn2650 &ppsl(uint8_t bits) { return put({0x77, bits}); }
    constexpr SeqScn2650 &cpsl(uint8_t bits) { return put({0x75, bits}); }

    // BCTA,UN to
    constexpr SeqScn2650 &bcta(uint16_t to) { return put(0x1F).be16(to); }
};

}  // namespace scn2650
}  // namespace debugger
#endif

// Local Variables:
// mode: c++
// c-basic-offset: 4
// tab-width: 4
// End:
// vim: set ft=cpp et ts=4 sw=4:
