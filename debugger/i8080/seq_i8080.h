#ifndef __SEQ_I8080_H__
#define __SEQ_I8080_H__

#include "inst_i8080.h"
#include "seq.h"

namespace debugger {
namespace i8080 {

// A POP takes the injected bytes that follow it, not the stack.
struct SeqI8080 final : Seq<SeqI8080, uint8_t, 24> {
    constexpr SeqI8080 &lxiB(uint16_t v) { return put(0x01).le16(v); }
    constexpr SeqI8080 &lxiD(uint16_t v) { return put(0x11).le16(v); }
    constexpr SeqI8080 &lxiH(uint16_t v) { return put(0x21).le16(v); }
    constexpr SeqI8080 &lxiSp(uint16_t v) { return put(0x31).le16(v); }
    constexpr SeqI8080 &popPsw(uint16_t v) { return put(0xF1).le16(v); }

    constexpr SeqI8080 &pushPsw() { return put(0xF5); }
    constexpr SeqI8080 &pushB() { return put(0xC5); }
    constexpr SeqI8080 &pushD() { return put(0xD5); }
    constexpr SeqI8080 &pushH() { return put(0xE5); }
    constexpr SeqI8080 &rst0() { return put(0xC7); }

    constexpr SeqI8080 &di() { return put(InstI8080::DI); }
    constexpr SeqI8080 &ei() { return put(InstI8080::EI); }
    constexpr SeqI8080 &jmp(uint16_t to) { return put(0xC3).le16(to); }

    constexpr SeqI8080 &rim() { return put(0x20); }  // i8085
    constexpr SeqI8080 &movMA() { return put(0x77); }
};

}  // namespace i8080
}  // namespace debugger
#endif

// Local Variables:
// mode: c++
// c-basic-offset: 4
// tab-width: 4
// End:
// vim: set ft=cpp et ts=4 sw=4:
