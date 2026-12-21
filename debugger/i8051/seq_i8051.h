#ifndef __SEQ_I8051_H__
#define __SEQ_I8051_H__

#include "inst_i8051.h"
#include "seq.h"

namespace debugger {
namespace i8051 {

struct SeqI8051 final : Seq<SeqI8051, uint8_t, 8> {
    constexpr SeqI8051 &movA(uint8_t v) { return put({0x74, v}); }
    constexpr SeqI8051 &movAFrom(uint8_t addr) { return put({0xE5, addr}); }
    constexpr SeqI8051 &movxAtR0A() { return put(0xF2); }

    constexpr SeqI8051 &mov(uint8_t addr, uint8_t v) {
        return put({0x75, addr, v}).dropped(v);
    }
    constexpr SeqI8051 &ljmp(uint16_t to) {
        return put(0x02).be16(to).dropped(0);
    }
    // SJMP $, the four bytes of its two machine cycles.
    constexpr SeqI8051 &sjmpHere() {
        return put({InstI8051::SJMP, 0, InstI8051::SJMP_HERE, 0});
    }

private:
    // Two machine cycles fetch four bytes; the CPU discards the last of a
    // three-byte instruction's.
    constexpr SeqI8051 &dropped(uint8_t v) { return put(v); }
};

}  // namespace i8051
}  // namespace debugger
#endif

// Local Variables:
// mode: c++
// c-basic-offset: 4
// tab-width: 4
// End:
// vim: set ft=cpp et ts=4 sw=4:
