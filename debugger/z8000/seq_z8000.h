#ifndef __SEQ_Z8000_H__
#define __SEQ_Z8000_H__

#include "inst_z8000.h"
#include "seq.h"

namespace debugger {
namespace z8000 {

struct SeqZ8000 final : Seq<SeqZ8000, uint8_t, 80> {
    // Control registers, as LDCTL has them
    static constexpr uint8_t PSAPSEG = 0x4;
    static constexpr uint8_t PSAP = 0x5;  // PSAPOFF
    static constexpr uint8_t NSPSEG = 0x6;
    static constexpr uint8_t NSP = 0x7;  // NSPOFF

    // LD Rn, #v
    constexpr SeqZ8000 &ldR(uint8_t n, uint16_t v) {
        return be16(0x2100 | n).be16(v);
    }
    // LDCTL Rn, ctl
    constexpr SeqZ8000 &ldctlFrom(uint8_t n, uint8_t ctl) {
        return be16(0x7D00 | n << 4 | ctl);
    }
    // LDCTL ctl, R0
    constexpr SeqZ8000 &ldctlR0(uint8_t ctl) { return be16(0x7D08 | ctl); }

    // LDM addr, R0, #n ; stores
    constexpr SeqZ8000 &ldmTo(uint16_t addr, uint8_t n) {
        return be16(0x5C09).be16(n - 1).be16(addr);
    }
    // LDM R0, addr, #n ; loads
    constexpr SeqZ8000 &ldmFrom(uint16_t addr, uint8_t n) {
        return be16(0x5C01).be16(n - 1).be16(addr);
    }
    constexpr SeqZ8000 &ldps(uint16_t addr) { return be16(0x7900).be16(addr); }
    constexpr SeqZ8000 &jp(uint16_t to) { return be16(0x5E08).be16(to); }
    // JR $+2: fetches the exit again, after the stores before it
    constexpr SeqZ8000 &jrNext() { return be16(InstZ8000::JR_NEXT); }

    // The same in segmented mode, |addr| being segment << 16 | offset
    constexpr SeqZ8000 &ldmToSeg(uint32_t addr, uint8_t n) {
        return be16(0x5C09).be16(n - 1).segAddr(addr);
    }
    constexpr SeqZ8000 &ldmFromSeg(uint32_t addr, uint8_t n) {
        return be16(0x5C01).be16(n - 1).segAddr(addr);
    }
    constexpr SeqZ8000 &ldpsSeg(uint32_t addr) {
        return be16(0x7900).segAddr(addr);
    }
    constexpr SeqZ8000 &jpSeg(uint32_t to) { return be16(0x5E08).segAddr(to); }

    // Data LDM and LDPS read from the sequence itself
    constexpr SeqZ8000 &words(const uint16_t *v, uint8_t n) {
        for (uint8_t i = 0; i < n; ++i)
            be16(v[i]);
        return *this;
    }

private:
    // A long segmented address; bit 15 marks it
    constexpr SeqZ8000 &segAddr(uint32_t addr) {
        return be16(0x8000 | ((addr >> 16) & 0x7F) << 8).be16(addr);
    }
};

}  // namespace z8000
}  // namespace debugger
#endif

// Local Variables:
// mode: c++
// c-basic-offset: 4
// tab-width: 4
// End:
// vim: set ft=cpp et ts=4 sw=4:
