#ifndef __SEQ_I8048_H__
#define __SEQ_I8048_H__

#include "inst_i8048.h"
#include "seq.h"

namespace debugger {
namespace i8048 {

struct SeqI8048 final : Seq<SeqI8048, uint8_t, 12> {
    constexpr SeqI8048 &movA(uint8_t v) { return put({0x23, v}); }
    constexpr SeqI8048 &movAR(uint8_t n) { return put(0xF8 | n); }
    constexpr SeqI8048 &movRA(uint8_t n) { return put(0xA8 | n); }
    constexpr SeqI8048 &movR(uint8_t n, uint8_t v) {
        return put({uint8_t(0xB8 + n), v});
    }
    constexpr SeqI8048 &movAPsw() { return put(0xC7); }
    constexpr SeqI8048 &movPswA() { return put(0xD7); }

    constexpr SeqI8048 &movAAtR0() { return put(0xF0); }
    constexpr SeqI8048 &movAtR0(uint8_t v) { return put({0xB0, v}); }
    constexpr SeqI8048 &movxAtR0A() { return put(0x90); }
    constexpr SeqI8048 &decAtR0() { return put(0xC0); }  // OKI parts only

    constexpr SeqI8048 &clrF1() { return put(0xA5); }
    constexpr SeqI8048 &cplF1() { return put(0xB5); }
    constexpr SeqI8048 &nop() { return put(InstI8048::NOP); }
    constexpr SeqI8048 &selRb0() { return put(0xC5); }
    constexpr SeqI8048 &selRb1() { return put(0xD5); }
    constexpr SeqI8048 &selMb(uint8_t mb) { return put(InstI8048::SEL_MB(mb)); }
    // A11 comes from the MB flag.
    constexpr SeqI8048 &jmp(uint16_t to) {
        return put({InstI8048::JMP(to), lo(to)});
    }
};

}  // namespace i8048
}  // namespace debugger
#endif

// Local Variables:
// mode: c++
// c-basic-offset: 4
// tab-width: 4
// End:
// vim: set ft=cpp et ts=4 sw=4:
