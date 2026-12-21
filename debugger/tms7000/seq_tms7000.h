#ifndef __SEQ_TMS7000_H__
#define __SEQ_TMS7000_H__

#include "seq.h"

namespace debugger {
namespace tms7000 {

struct SeqTms7000 final : Seq<SeqTms7000, uint8_t, 20> {
    constexpr SeqTms7000 &dint() { return put(0x06); }
    constexpr SeqTms7000 &stsp() { return put(0x09); }
    constexpr SeqTms7000 &reti() { return put(0x0B); }
    constexpr SeqTms7000 &ldsp() { return put(0x0D); }
    constexpr SeqTms7000 &pushSt() { return put(0x0E); }
    constexpr SeqTms7000 &pushA() { return put(0xB8); }
    constexpr SeqTms7000 &popA() { return put(0xB9); }

    constexpr SeqTms7000 &movBA() { return put(0x62); }  // MOV B, A
    constexpr SeqTms7000 &movImmA(uint8_t v) { return put({0x22, v}); }
    constexpr SeqTms7000 &movImmB(uint8_t v) { return put({0x52, v}); }
    constexpr SeqTms7000 &lda(uint16_t addr) { return put(0x8A).be16(addr); }
    constexpr SeqTms7000 &sta(uint16_t addr) { return put(0x8B).be16(addr); }
};

}  // namespace tms7000
}  // namespace debugger
#endif

// Local Variables:
// mode: c++
// c-basic-offset: 4
// tab-width: 4
// End:
// vim: set ft=cpp et ts=4 sw=4:
