#ifndef __SEQ_H8300_H__
#define __SEQ_H8300_H__

#include "seq.h"

namespace debugger {
namespace h8300 {

struct SeqH8300 final : Seq<SeqH8300, uint8_t, 40> {
    // MOV.W #v, Rn
    constexpr SeqH8300 &movW(uint16_t v, uint8_t rn) {
        return put({0x79, rn}).be16(v);
    }
    // MOV.W Rn, @to:16
    constexpr SeqH8300 &movWTo(uint8_t rn, uint16_t to) {
        return put({0x6B, uint8_t(0x80 | rn)}).be16(to);
    }
    // MOV.B RnL, @to:16
    constexpr SeqH8300 &movBLTo(uint8_t rn, uint16_t to) {
        return put({0x6A, uint8_t(0x88 | rn)}).be16(to);
    }
    // BCLR #bit, @to:8, in page H'FF
    constexpr SeqH8300 &bclr(uint8_t bit, uint8_t to) {
        return put({0x7F, to, 0x72, uint8_t(bit << 4)});
    }
    // STC CCR, RnL
    constexpr SeqH8300 &stcL(uint8_t rn) {
        return put({0x02, uint8_t(0x08 | rn)});
    }
    // LDC #v, CCR
    constexpr SeqH8300 &ldc(uint8_t v) { return put({0x07, v}); }
    // JMP @to:16
    constexpr SeqH8300 &jmp(uint16_t to) { return put({0x5A, 0x00}).be16(to); }
    // Back to the first byte: the displacement is from the end of the BRA.
    constexpr SeqH8300 &braOrg() {
        const uint8_t back = -(size() + 2);
        return put({0x40, back});
    }
};

}  // namespace h8300
}  // namespace debugger
#endif

// Local Variables:
// mode: c++
// c-basic-offset: 4
// tab-width: 4
// End:
// vim: set ft=cpp et ts=4 sw=4:
