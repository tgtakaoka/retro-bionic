#ifndef __SEQ_MC68000_H__
#define __SEQ_MC68000_H__

#include "inst_mc68000.h"
#include "seq.h"

namespace debugger {
namespace mc68000 {

// The restore takes far more than the save: each gives its |MAX|.
template <uint_fast8_t MAX>
struct SeqMc68000 final : Seq<SeqMc68000<MAX>, uint8_t, MAX> {
    // MOVE.L #v,Dn
    constexpr SeqMc68000 &moveImmD(uint8_t n, uint32_t v) {
        return this->be16(0x203C | n << 9).be32(v);
    }
    // MOVEA.L #v,An
    constexpr SeqMc68000 &moveaImm(uint8_t n, uint32_t v) {
        return this->be16(0x207C | n << 9).be32(v);
    }
    // MOVEM.L D0-D7/A0-A6,-(A7)
    constexpr SeqMc68000 &movemPush() { return this->be32(0x48E7FFFE); }
    // MOVE.L A0,-(A7)
    constexpr SeqMc68000 &moveA0Push() { return this->be16(0x2F08); }
    // MOVE SR,-(A7)
    constexpr SeqMc68000 &moveSrPush() { return this->be16(0x40E7); }

    constexpr SeqMc68000 &moveUspA0() { return this->be16(0x4E68); }
    constexpr SeqMc68000 &moveA0Usp() { return this->be16(0x4E60); }
    // MOVEC Rc,A0 and A0,Rc
    constexpr SeqMc68000 &movecA0From(uint16_t rc) {
        return this->be16(0x4E7A).be16(0x8000 | rc);
    }
    constexpr SeqMc68000 &movecA0To(uint16_t rc) {
        return this->be16(0x4E7B).be16(0x8000 | rc);
    }

    // BRA.S back to the sequence's origin: the displacement is from the
    // BRA plus 2.
    constexpr SeqMc68000 &braOrg() {
        const uint8_t disp = -(this->size() + 2);
        return this->put({0x60, disp});
    }
    constexpr SeqMc68000 &rte() { return this->be16(InstMc68000::RTE); }
};

}  // namespace mc68000
}  // namespace debugger
#endif

// Local Variables:
// mode: c++
// c-basic-offset: 4
// tab-width: 4
// End:
// vim: set ft=cpp et ts=4 sw=4:
