#ifndef __SEQ_INS8060_H__
#define __SEQ_INS8060_H__

#include "seq.h"

namespace debugger {
namespace ins8060 {

struct SeqIns8060 final : Seq<SeqIns8060, uint8_t, 32> {
    // ST disp(PC): the PC is at |disp| itself, so -1 stores at the ST.
    constexpr SeqIns8060 &st(int8_t disp) { return put({0xC8, uint8_t(disp)}); }
    constexpr SeqIns8060 &ldi(uint8_t v) { return put({0xC4, v}); }

    constexpr SeqIns8060 &lde() { return put(0x40); }
    constexpr SeqIns8060 &xae() { return put(0x01); }
    constexpr SeqIns8060 &csa() { return put(0x06); }
    constexpr SeqIns8060 &cas() { return put(0x07); }
    constexpr SeqIns8060 &dint() { return put(0x04); }

    // Pointer |n|: P1-P3
    constexpr SeqIns8060 &xpal(uint8_t n) { return put(0x30 | n); }
    constexpr SeqIns8060 &xpah(uint8_t n) { return put(0x34 | n); }
    constexpr SeqIns8060 &xppc(uint8_t n) { return put(0x3C | n); }
};

}  // namespace ins8060
}  // namespace debugger
#endif

// Local Variables:
// mode: c++
// c-basic-offset: 4
// tab-width: 4
// End:
// vim: set ft=cpp et ts=4 sw=4:
