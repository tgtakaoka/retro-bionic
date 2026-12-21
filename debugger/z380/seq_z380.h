#ifndef __SEQ_Z380_H__
#define __SEQ_Z380_H__

#include "inst_z380.h"
#include "seq.h"

namespace debugger {
namespace z380 {

struct SeqZ380 final : Seq<SeqZ380, uint8_t, 96> {
    // The prefix of an instruction on IX or IY
    static constexpr uint8_t IX = 0xDD;
    static constexpr uint8_t IY = 0xFD;

    constexpr SeqZ380 &nop() { return put(InstZ380::NOP); }
    constexpr SeqZ380 &xorA() { return put(0xAF); }
    constexpr SeqZ380 &ldA(uint8_t v) { return put({0x3E, v}); }
    constexpr SeqZ380 &ldSp(uint16_t v) { return put(0x31).le16(v); }
    constexpr SeqZ380 &ldRA() { return put({0xED, 0x4F}); }
    constexpr SeqZ380 &ldAR() { return put({0xED, 0x5F}); }
    constexpr SeqZ380 &ldAtHlA() { return put(0x77); }  // LD (HL), A
    constexpr SeqZ380 &out0A(uint8_t port) { return put({0xED, 0x39, port}); }

    // Decoder directives, for the next instruction only
    constexpr SeqZ380 &ddirW() { return put({0xDD, 0xC0}); }
    constexpr SeqZ380 &ddirLw() { return put({0xFD, 0xC0}); }
    constexpr SeqZ380 &ddirIw() { return put({0xFD, 0xC3}); }
    // The next instruction takes a 32-bit immediate
    constexpr SeqZ380 &ddirIwLw() { return put({0xFD, 0xC2}); }

    constexpr SeqZ380 &ldBc32(uint32_t v) {
        return ddirIwLw().put(0x01).le32(v);
    }
    constexpr SeqZ380 &ldDe32(uint32_t v) {
        return ddirIwLw().put(0x11).le32(v);
    }
    constexpr SeqZ380 &ldHl32(uint32_t v) {
        return ddirIwLw().put(0x21).le32(v);
    }
    constexpr SeqZ380 &ldSp32(uint32_t v) {
        return ddirIwLw().put(0x31).le32(v);
    }
    constexpr SeqZ380 &ldIndex32(uint8_t prefix, uint32_t v) {
        return ddirIwLw().put({prefix, 0x21}).le32(v);
    }
    // With I's extension Iz, under ddirLw()
    constexpr SeqZ380 &ldIHl() { return put({0xDD, 0x47}); }
    constexpr SeqZ380 &ldHlI() { return put({0xDD, 0x57}); }

    constexpr SeqZ380 &ldctlHlSr() { return put({0xED, 0xC0}); }
    constexpr SeqZ380 &ldctlDsr(uint8_t v) { return put({0xED, 0xDA, v}); }
    // LDCTL XSR, v or LDCTL YSR, v
    constexpr SeqZ380 &ldctlIndex(uint8_t prefix, uint8_t v) {
        return put({prefix, 0xDA, v});
    }
    constexpr SeqZ380 &setcXm() { return put({0xFD, 0xF7}); }
    constexpr SeqZ380 &setcLw() { return put({0xDD, 0xF7}); }
    constexpr SeqZ380 &rescLw() { return put({0xDD, 0xFF}); }

    constexpr SeqZ380 &pushAf() { return put(0xF5); }
    constexpr SeqZ380 &pushBc() { return put(0xC5); }
    constexpr SeqZ380 &pushDe() { return put(0xD5); }
    constexpr SeqZ380 &pushHl() { return put(0xE5); }
    constexpr SeqZ380 &pushIndex(uint8_t prefix) { return put({prefix, 0xE5}); }
    constexpr SeqZ380 &popAf() { return put(0xF1); }  // from memory
    constexpr SeqZ380 &swapBc() { return put({0xED, 0x0E}); }
    constexpr SeqZ380 &swapDe() { return put({0xED, 0x1E}); }
    constexpr SeqZ380 &swapHl() { return put({0xED, 0x3E}); }
    constexpr SeqZ380 &swapIndex(uint8_t prefix) { return put({prefix, 0x3E}); }
    constexpr SeqZ380 &exAf() { return put(0x08); }

    // All 32 bits as two words, in Word mode; the SWAPs undo each other
    constexpr SeqZ380 &pushBc32() {
        return pushBc().swapBc().pushBc().swapBc();
    }
    constexpr SeqZ380 &pushDe32() {
        return pushDe().swapDe().pushDe().swapDe();
    }
    constexpr SeqZ380 &pushHl32() {
        return pushHl().swapHl().pushHl().swapHl();
    }
    constexpr SeqZ380 &pushIndex32(uint8_t prefix) {
        return pushIndex(prefix).swapIndex(prefix).pushIndex(prefix).swapIndex(
                prefix);
    }

    constexpr SeqZ380 &di() { return put(0xF3); }
    constexpr SeqZ380 &ei() { return put(0xFB); }

    constexpr SeqZ380 &call(uint16_t to) { return put(0xCD).le16(to); }
    constexpr SeqZ380 &jp(uint16_t to) { return put(InstZ380::JP).le16(to); }
    constexpr SeqZ380 &jp32(uint32_t to) {
        return ddirIw().put(InstZ380::JP).le32(to);
    }
    // JR $+2: fetches the exit again, after the writes and reads before it
    constexpr SeqZ380 &jrNext() { return put({0x18, 0x00}); }
    // JR back to the first byte of the sequence
    constexpr SeqZ380 &jrOrg() { return put({0x18, uint8_t(-(size() + 2))}); }
    constexpr SeqZ380 &retn() {
        return put({InstZ380::RETN_PREFIX, InstZ380::RETN});
    }
};

}  // namespace z380
}  // namespace debugger
#endif

// Local Variables:
// mode: c++
// c-basic-offset: 4
// tab-width: 4
// End:
// vim: set ft=cpp et ts=4 sw=4:
