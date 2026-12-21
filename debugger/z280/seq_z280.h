#ifndef __SEQ_Z280_H__
#define __SEQ_Z280_H__

#include "inst_z280.h"
#include "seq.h"

namespace debugger {
namespace z280 {

struct SeqZ280 final : Seq<SeqZ280, uint8_t, 32> {
    // Internal I/O registers, by LDCTL (C)
    static constexpr uint8_t MSR = 0x00;    // Master Status
    static constexpr uint8_t IOP = 0x08;    // I/O Page
    static constexpr uint8_t CACHE = 0x12;  // Cache Control

    constexpr SeqZ280 &nop() { return put(InstZ280::NOP); }
    constexpr SeqZ280 &pcache() { return put({0xED, 0x65}); }

    constexpr SeqZ280 &ldA(uint8_t v) { return put({0x3E, v}); }
    constexpr SeqZ280 &ldC(uint8_t v) { return put({0x0E, v}); }
    constexpr SeqZ280 &ldBc(uint16_t v) { return put(0x01).le16(v); }
    constexpr SeqZ280 &ldDe(uint16_t v) { return put(0x11).le16(v); }
    constexpr SeqZ280 &ldHl(uint16_t v) { return put(0x21).le16(v); }
    constexpr SeqZ280 &ldSp(uint16_t v) { return put(0x31).le16(v); }
    constexpr SeqZ280 &ldIx(uint16_t v) { return put({0xDD, 0x21}).le16(v); }
    constexpr SeqZ280 &ldIy(uint16_t v) { return put({0xFD, 0x21}).le16(v); }
    constexpr SeqZ280 &ldIA() { return put({0xED, 0x47}); }
    constexpr SeqZ280 &ldRA() { return put({0xED, 0x4F}); }
    constexpr SeqZ280 &ldAI() { return put({0xED, 0x57}); }
    constexpr SeqZ280 &ldAR() { return put({0xED, 0x5F}); }
    constexpr SeqZ280 &ldAtHlA() { return put(0x77); }        // LD (HL), A
    constexpr SeqZ280 &outCA() { return put({0xED, 0x79}); }  // OUT (C), A

    // LDCTL HL, (C) and LDCTL (C), HL
    constexpr SeqZ280 &ldctlHlC() { return put({0xED, 0x66}); }
    constexpr SeqZ280 &ldctlCHl() { return put({0xED, 0x6E}); }
    constexpr SeqZ280 &ldctlHlUsp() { return put({0xED, 0x87}); }
    constexpr SeqZ280 &ldctlUspHl() { return put({0xED, 0x8F}); }
    // LDCTL (C), HL, C and HL loaded for it
    constexpr SeqZ280 &ldctl(uint8_t reg, uint16_t v) {
        return ldC(reg).ldHl(v).ldctlCHl();
    }

    constexpr SeqZ280 &pushAf() { return put(0xF5); }
    constexpr SeqZ280 &pushBc() { return put(0xC5); }
    constexpr SeqZ280 &pushDe() { return put(0xD5); }
    constexpr SeqZ280 &pushHl() { return put(0xE5); }
    constexpr SeqZ280 &pushIx() { return put({0xDD, 0xE5}); }
    constexpr SeqZ280 &pushIy() { return put({0xFD, 0xE5}); }
    constexpr SeqZ280 &popAf() { return put(0xF1); }  // from memory
    constexpr SeqZ280 &exAf() { return put(0x08); }
    constexpr SeqZ280 &exx() { return put(0xD9); }

    constexpr SeqZ280 &call(uint16_t to) { return put(0xCD).le16(to); }
    constexpr SeqZ280 &jp(uint16_t to) { return put(InstZ280::JP).le16(to); }
    // JR $+2: fetches the exit again, after the writes and reads before it
    constexpr SeqZ280 &jrNext() { return put({0x18, 0x00}); }
    // JR back to the first byte of the sequence
    constexpr SeqZ280 &jrOrg() { return put({0x18, uint8_t(-(size() + 2))}); }
    constexpr SeqZ280 &retn() {
        return put({InstZ280::RETN_PREFIX, InstZ280::RETN});
    }
    constexpr SeqZ280 &retil() {
        return put({InstZ280::RETN_PREFIX, InstZ280::RETIL});
    }
};

}  // namespace z280
}  // namespace debugger
#endif

// Local Variables:
// mode: c++
// c-basic-offset: 4
// tab-width: 4
// End:
// vim: set ft=cpp et ts=4 sw=4:
