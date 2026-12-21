#ifndef __SEQ_MC68HC12_H__
#define __SEQ_MC68HC12_H__

#include "inst_mc68hc12.h"
#include "seq.h"

namespace debugger {
namespace mc68hc12 {

struct SeqMc68hc12 final : Seq<SeqMc68hc12, uint8_t, 28> {
    constexpr SeqMc68hc12 &ldaa(uint8_t v) {
        return put({InstMc68hc12::LDAA_IMM, v});
    }
    constexpr SeqMc68hc12 &ldaaExt(uint16_t from) {
        return put(InstMc68hc12::LDAA_EXT).be16(from);
    }
    constexpr SeqMc68hc12 &ldd(uint16_t v) {
        return put(InstMc68hc12::LDD_IMM).be16(v);
    }
    constexpr SeqMc68hc12 &lds(uint16_t v) {
        return put(InstMc68hc12::LDS_IMM).be16(v);
    }
    constexpr SeqMc68hc12 &staaExt(uint16_t to) {
        return put(InstMc68hc12::STAA_EXT).be16(to);
    }

    constexpr SeqMc68hc12 &psha() { return put(InstMc68hc12::PSHA); }
    constexpr SeqMc68hc12 &pshd() { return put(InstMc68hc12::PSHD); }

    // Back to the park, the sequence's origin.
    constexpr SeqMc68hc12 &braPark() {
        const uint8_t disp = -(size() + 2);
        return put({InstMc68hc12::BRA, disp});
    }
    constexpr SeqMc68hc12 &rti() { return put(InstMc68hc12::RTI); }
    constexpr SeqMc68hc12 &swi() { return put(InstMc68hc12::SWI); }
};

}  // namespace mc68hc12
}  // namespace debugger
#endif

// Local Variables:
// mode: c++
// c-basic-offset: 4
// tab-width: 4
// End:
// vim: set ft=cpp et ts=4 sw=4:
