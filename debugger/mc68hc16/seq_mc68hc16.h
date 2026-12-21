#ifndef __SEQ_MC68HC16_H__
#define __SEQ_MC68HC16_H__

#include "seq.h"

namespace debugger {
namespace mc68hc16 {

struct SeqMc68hc16 final : Seq<SeqMc68hc16, uint8_t, 16> {
    constexpr SeqMc68hc16 &ldab(uint8_t v) { return put({0xF5, v}); }
    constexpr SeqMc68hc16 &lds(uint16_t v) { return be16(0x37BF).be16(v); }
    constexpr SeqMc68hc16 &tbek() { return be16(0x27FA); }
    constexpr SeqMc68hc16 &tbsk() { return be16(0x379F); }

    // The address is in the bank EK selects.
    constexpr SeqMc68hc16 &clr(uint16_t to) { return be16(0x1735).be16(to); }
    constexpr SeqMc68hc16 &clrw(uint16_t to) { return be16(0x2735).be16(to); }

    // PSHM D,E,X,Y,Z,K,CCR
    constexpr SeqMc68hc16 &pshmAll() { return be16(0x347F); }
    // PULM D,E,X,Y,Z,K: RTI takes the CCR.
    constexpr SeqMc68hc16 &pulmAll() { return be16(0x357E); }
    constexpr SeqMc68hc16 &pshmac() { return be16(0x27B8); }
    constexpr SeqMc68hc16 &pulmac() { return be16(0x27B9); }

    // Back to the sequence's origin: the displacement is from the BRA
    // plus 6.
    constexpr SeqMc68hc16 &braOrg() {
        const uint8_t disp = -(size() + 6);
        return put({0xB0, disp});
    }
    constexpr SeqMc68hc16 &rti() { return be16(0x2777); }
};

}  // namespace mc68hc16
}  // namespace debugger
#endif

// Local Variables:
// mode: c++
// c-basic-offset: 4
// tab-width: 4
// End:
// vim: set ft=cpp et ts=4 sw=4:
