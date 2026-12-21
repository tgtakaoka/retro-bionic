#ifndef __SEQ_H8500_H__
#define __SEQ_H8500_H__

#include "seq.h"

namespace debugger {
namespace h8500 {

struct SeqH8500 final : Seq<SeqH8500, uint8_t, 40> {
    // Control registers by their code in LDC and STC.
    enum Cr : uint8_t {
        BR = 3,
        EP = 4,
        DP = 5,
        TP = 7,
    };

    constexpr SeqH8500 &ldcB(uint8_t v, Cr cr) {
        return put({0x04, v, uint8_t(0x88 | cr)});
    }
    constexpr SeqH8500 &stcB(Cr cr, uint8_t rn) {
        return put({uint8_t(0xA0 | rn), uint8_t(0x98 | cr)});
    }
    // Bit n of |list| is Rn: stored at @-SP.
    constexpr SeqH8500 &stm(uint8_t list) { return put({0x12, list}); }

    // MOV:I.W #v, Rn
    constexpr SeqH8500 &movIW(uint16_t v, uint8_t rn) {
        return put(0x58 | rn).be16(v);
    }
    // MOV:G.B #v, @to:16
    constexpr SeqH8500 &movGB(uint8_t v, uint16_t to) {
        return put(0x15).be16(to).put({0x06, v});
    }
    // BSET.B #bit, @to:16
    constexpr SeqH8500 &bsetB(uint8_t bit, uint16_t to) {
        return put(0x15).be16(to).put(0xC0 | bit);
    }

    constexpr SeqH8500 &rte() { return put(0x0A); }
    // Back to the first byte: the displacement is from the end of the BRA.
    constexpr SeqH8500 &braOrg() {
        const uint8_t back = -(size() + 2);
        return put({0x20, back});
    }
};

}  // namespace h8500
}  // namespace debugger
#endif

// Local Variables:
// mode: c++
// c-basic-offset: 4
// tab-width: 4
// End:
// vim: set ft=cpp et ts=4 sw=4:
