#ifndef __SEQ_I8096_H__
#define __SEQ_I8096_H__

#include "inst_i8096.h"
#include "seq.h"

namespace debugger {
namespace i8096 {

struct SeqI8096 final : Seq<SeqI8096, uint8_t, 16> {
    constexpr SeqI8096 &ldb(uint8_t reg, uint8_t v) {
        return put({0xB1, v, reg});
    }
    constexpr SeqI8096 &ld(uint8_t reg, uint16_t v) {
        return put(0xA1).le16(v).put(reg);
    }

    // At |addr|, as addr[0]
    constexpr SeqI8096 &stb(uint8_t reg, uint16_t addr) {
        return put({0xC7, 0x01}).le16(addr).put(reg);
    }
    constexpr SeqI8096 &st(uint8_t reg, uint16_t addr) {
        return put({0xC3, 0x01}).le16(addr).put(reg);
    }
    constexpr SeqI8096 &push(uint16_t addr) {
        return put({0xCB, 0x01}).le16(addr);
    }
    constexpr SeqI8096 &pop(uint16_t addr) {
        return put({0xCF, 0x01}).le16(addr);
    }

    constexpr SeqI8096 &pushf() { return put(0xF2); }
    constexpr SeqI8096 &popf() { return put(0xF3); }
    constexpr SeqI8096 &pusha() { return put(0xF4); }
    constexpr SeqI8096 &popa() { return put(0xF5); }
    constexpr SeqI8096 &dpts() { return put(InstI8096::DPTS); }

    // SJMP back to the first byte of the sequence
    constexpr SeqI8096 &sjmpOrg() {
        const uint16_t disp = -(size() + 2);
        return put({uint8_t(0x20 | (hi(disp) & 7)), lo(disp)});
    }
    // LJMP |to| in a sequence that starts at |org|
    constexpr SeqI8096 &ljmp(uint16_t to, uint16_t org) {
        const uint16_t next = org + size() + 3;
        return put(0xE7).le16(to - next);
    }
};

}  // namespace i8096
}  // namespace debugger
#endif

// Local Variables:
// mode: c++
// c-basic-offset: 4
// tab-width: 4
// End:
// vim: set ft=cpp et ts=4 sw=4:
