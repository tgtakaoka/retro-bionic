#ifndef __SEQ_MN1613_H__
#define __SEQ_MN1613_H__

#include "seq.h"

namespace debugger {
namespace mn1613 {

struct SeqMn1613 final : Seq<SeqMn1613, uint16_t, 2> {
    constexpr SeqMn1613 &mvwi(uint8_t rd, uint16_t v) {
        return put(0x780F | (rd << 8)).put(v);
    }
};

}  // namespace mn1613
}  // namespace debugger
#endif

// Local Variables:
// mode: c++
// c-basic-offset: 4
// tab-width: 4
// End:
// vim: set ft=cpp et ts=4 sw=4:
