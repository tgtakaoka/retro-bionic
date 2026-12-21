#ifndef __SEQ_MOS6502_H__
#define __SEQ_MOS6502_H__

#include "inst_mos6502.h"
#include "seq.h"

namespace debugger {
namespace mos6502 {

/**
 * Of the MOS6502 family and the W65C816S, one byte for each bus cycle that
 * reads.
 */
struct SeqMos6502 final : Seq<SeqMos6502, uint8_t, 36> {
    // 6502:  JSR PCL --- PCH
    // 65816: JSR PCL PCH ---
    // Both bytes PCH may be read from hold it; the other is discarded.
    constexpr SeqMos6502 &jsr(uint16_t to) {
        return put({0x20, lo(to), hi(to), hi(to)});
    }

    constexpr SeqMos6502 &php() { return implied(0x08); }
    constexpr SeqMos6502 &pha() { return implied(0x48); }
    constexpr SeqMos6502 &txa() { return implied(0x8A); }
    constexpr SeqMos6502 &tya() { return implied(0x98); }
    constexpr SeqMos6502 &txs() { return implied(0x9A); }
    constexpr SeqMos6502 &sec() { return implied(InstMos6502::SEC); }
    constexpr SeqMos6502 &clc() { return implied(InstMos6502::CLC); }

    constexpr SeqMos6502 &lda(uint8_t v) { return put({0xA9, v}); }
    constexpr SeqMos6502 &ldx(uint8_t v) { return put({0xA2, v}); }
    constexpr SeqMos6502 &ldy(uint8_t v) { return put({0xA0, v}); }

    // RTI and the frame it pulls, after the fetch of the next opcode and a
    // stack cycle
    constexpr SeqMos6502 &rti(uint8_t p, uint16_t pc) {
        return put({0x40, DROPPED, DROPPED, p}).le16(pc);
    }

    // The W65C816S' own
    constexpr SeqMos6502 &jsl(uint8_t bank, uint16_t to) {
        return put(0x22).le16(to).put({DROPPED, bank});
    }
    constexpr SeqMos6502 &rep(uint8_t p) { return put({0xC2, p, DROPPED}); }
    constexpr SeqMos6502 &xce() { return implied(0xFB); }
    constexpr SeqMos6502 &phb() { return implied(0x8B); }
    constexpr SeqMos6502 &phx() { return implied(0xDA); }
    constexpr SeqMos6502 &phy() { return implied(0x5A); }
    constexpr SeqMos6502 &phd() { return implied(0x0B); }
    constexpr SeqMos6502 &tcd() { return implied(0x5B); }
    constexpr SeqMos6502 &tcs() { return implied(0x1B); }
    // With M=0 and X=0
    constexpr SeqMos6502 &lda16(uint16_t v) { return put(0xA9).le16(v); }
    constexpr SeqMos6502 &ldx16(uint16_t v) { return put(0xA2).le16(v); }
    constexpr SeqMos6502 &ldy16(uint16_t v) { return put(0xA0).le16(v); }
    // PLB, and the byte it pulls
    constexpr SeqMos6502 &plb(uint8_t bank) {
        return put({0xAB, DROPPED, DROPPED, bank});
    }
    constexpr SeqMos6502 &rti(uint8_t p, uint16_t pc, uint8_t bank) {
        return rti(p, pc).put(bank);
    }

private:
    // A cycle whose read the CPU discards: a dummy read or a stack cycle.
    static constexpr uint8_t DROPPED = 0xFF;

    constexpr SeqMos6502 &implied(uint8_t opc) { return put({opc, DROPPED}); }
};

}  // namespace mos6502
}  // namespace debugger
#endif

// Local Variables:
// mode: c++
// c-basic-offset: 4
// tab-width: 4
// End:
// vim: set ft=cpp et ts=4 sw=4:
