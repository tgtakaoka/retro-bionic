#ifndef __SEQ_TMS9900_H__
#define __SEQ_TMS9900_H__

#include "seq.h"

namespace debugger {
namespace tms9900 {

struct SeqTms9900 final : Seq<SeqTms9900, uint16_t, 4> {
    // The three words it reads, in the order the chip does: ST, PC, WP
    // from WR15, WR14, WR13, or PC, ST, WP on the TMS9995 and TMS99105.
    constexpr SeqTms9900 &rtwp(uint16_t v1, uint16_t v2, uint16_t v3) {
        return put({0x0380, v1, v2, v3});
    }

    // MOV and MOVB @src, @dst in the order of the bus: the source's
    // address, srcData() read from it unless it is on-chip, and dst().
    constexpr SeqTms9900 &movFrom(uint16_t src) { return put({0xC820, src}); }
    constexpr SeqTms9900 &movbFrom(uint16_t src) { return put({0xD820, src}); }
    constexpr SeqTms9900 &srcData(uint16_t v) { return put(v); }
    constexpr SeqTms9900 &dst(uint16_t addr) { return put(addr); }
};

}  // namespace tms9900
}  // namespace debugger
#endif

// Local Variables:
// mode: c++
// c-basic-offset: 4
// tab-width: 4
// End:
// vim: set ft=cpp et ts=4 sw=4:
