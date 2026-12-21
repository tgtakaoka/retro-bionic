#ifndef __SEQ_Z8_H__
#define __SEQ_Z8_H__

#include "seq.h"

namespace debugger {
namespace z8 {

struct SeqZ8 final : Seq<SeqZ8, uint8_t, 16> {
    constexpr SeqZ8 &di() { return put(0x8F); }
    constexpr SeqZ8 &incw(uint8_t rr) { return put({0xA0, rr}); }
    constexpr SeqZ8 &decw(uint8_t rr) { return put({0x80, rr}); }
    constexpr SeqZ8 &push(uint8_t reg) { return put({0x70, reg}); }

    // SRP #v; the Super8's SRP0 and SRP1 are told apart by bits of |v|
    constexpr SeqZ8 &srp(uint8_t v) { return put({0x31, v}); }

    // LD reg, #v
    constexpr SeqZ8 &ldImm(uint8_t reg, uint8_t v) {
        return put({0xE6, reg, v});
    }
    // LD rn, #v
    constexpr SeqZ8 &ldR(uint8_t n, uint8_t v) {
        return put({uint8_t(n << 4 | 0x0C), v});
    }
    // LD R0, reg
    constexpr SeqZ8 &ldR0(uint8_t reg) { return put({0x08, reg}); }
    // LDE @RR0, Rn
    constexpr SeqZ8 &ldeZ86(uint8_t n) { return put({0x92, uint8_t(n << 4)}); }
    constexpr SeqZ8 &ldeZ88(uint8_t n) {
        return put({0xD3, uint8_t(n << 4 | 1)});
    }

    // The Super8's
    constexpr SeqZ8 &orImm(uint8_t reg, uint8_t v) {
        return put({0x46, reg, v});
    }
    constexpr SeqZ8 &andImm(uint8_t reg, uint8_t v) {
        return put({0x56, reg, v});
    }
    // LD R0, @R0
    constexpr SeqZ8 &ldR0AtR0() { return put({0xC7, 0x00}); }
    // LD @reg, #v
    constexpr SeqZ8 &ldAtImm(uint8_t reg, uint8_t v) {
        return put({0xD6, reg, v});
    }

    constexpr SeqZ8 &jp(uint16_t to) { return put(0x8D).be16(to); }
    // Pops |flags| and |pc|, after it reads the next byte and drops it
    constexpr SeqZ8 &iret(uint8_t flags, uint16_t pc) {
        constexpr uint8_t dropped = 0;
        return put({0xBF, dropped, flags}).be16(pc);
    }
};

}  // namespace z8
}  // namespace debugger
#endif

// Local Variables:
// mode: c++
// c-basic-offset: 4
// tab-width: 4
// End:
// vim: set ft=cpp et ts=4 sw=4:
