#ifndef __SEQ_Z80_H__
#define __SEQ_Z80_H__

#include "seq.h"

namespace debugger {
namespace z80 {

// A POP takes the injected bytes that follow it, not the stack.
struct SeqZ80 final : Seq<SeqZ80, uint8_t, 16> {
    constexpr SeqZ80 &ldA(uint8_t v) { return put({0x3E, v}); }
    constexpr SeqZ80 &ldAI() { return put({0xED, 0x57}); }
    constexpr SeqZ80 &ldIA() { return put({0xED, 0x47}); }
    constexpr SeqZ80 &ldSp(uint16_t v) { return put(0x31).le16(v); }
    constexpr SeqZ80 &outA(uint8_t port) { return put({0xD3, port}); }

    constexpr SeqZ80 &xorA() { return put(0xAF); }
    constexpr SeqZ80 &out0A(uint8_t port) { return put({0xED, 0x39, port}); }

    constexpr SeqZ80 &pushAf() { return put(0xF5); }
    constexpr SeqZ80 &pushBc() { return put(0xC5); }
    constexpr SeqZ80 &pushDe() { return put(0xD5); }
    constexpr SeqZ80 &pushHl() { return put(0xE5); }
    constexpr SeqZ80 &pushIx() { return put({0xDD, 0xE5}); }
    constexpr SeqZ80 &pushIy() { return put({0xFD, 0xE5}); }

    constexpr SeqZ80 &popAf(uint16_t v) { return put(0xF1).le16(v); }
    constexpr SeqZ80 &popBc(uint16_t v) { return put(0xC1).le16(v); }
    constexpr SeqZ80 &popDe(uint16_t v) { return put(0xD1).le16(v); }
    constexpr SeqZ80 &popHl(uint16_t v) { return put(0xE1).le16(v); }
    constexpr SeqZ80 &popIx(uint16_t v) { return put({0xDD, 0xE1}).le16(v); }
    constexpr SeqZ80 &popIy(uint16_t v) { return put({0xFD, 0xE1}).le16(v); }

    constexpr SeqZ80 &exAf() { return put(0x08); }
    constexpr SeqZ80 &exx() { return put(0xD9); }
    constexpr SeqZ80 &di() { return put(0xF3); }
    constexpr SeqZ80 &ei() { return put(0xFB); }

    constexpr SeqZ80 &rst0() { return put(0xC7); }
    constexpr SeqZ80 &jp(uint16_t to) { return put(0xC3).le16(to); }
    constexpr SeqZ80 &jr(int8_t disp) { return put({0x18, uint8_t(disp)}); }
};

}  // namespace z80
}  // namespace debugger
#endif

// Local Variables:
// mode: c++
// c-basic-offset: 4
// tab-width: 4
// End:
// vim: set ft=cpp et ts=4 sw=4:
