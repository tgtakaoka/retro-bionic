#ifndef __SEQ_H16_H__
#define __SEQ_H16_H__

#include "inst_h16.h"
#include "seq.h"

namespace debugger {
namespace h16 {

struct SeqH16 final : Seq<SeqH16, uint8_t, 64> {
    // Control registers by their code in LDC and STC.
    enum Cr : uint8_t {
        VBNR = 0x01,
        CBNR = 0x40,
        BSP = 0x41,
        BMR = 0x80,
        GBNR = 0x81,
        EBR = 0xC0,
        RBR = 0xC1,
        USP = 0xC2,
        IBR = 0xC3,
    };

    constexpr SeqH16 &stc(Cr cr, uint8_t rn) {
        return put({0xFC, cr, uint8_t(0x40 | rn)});
    }
    constexpr SeqH16 &ldc(uint8_t v, Cr cr) { return put({0xFB, cr, 0x71, v}); }
    constexpr SeqH16 &ldcPop(Cr cr) { return put({0xFB, cr, 0x5F}); }  // @R15+

    // Bit n of |list| is Rn: stored at @-R15, loaded from @R15+.
    constexpr SeqH16 &stmL(uint16_t list) {
        return put({0x72, 0x6F}).be16(list);
    }
    constexpr SeqH16 &ldmL(uint16_t list) {
        return put({0x76, 0x5F}).be16(list);
    }

    constexpr SeqH16 &movLR15(uint32_t v) {
        return put({0x0E, 0x73}).be32(v).put(0x4F);
    }
    // MOV:G @from, @to
    constexpr SeqH16 &movGB(uint32_t from, uint32_t to) {
        return put(0x0C).at(from).at(to);
    }
    constexpr SeqH16 &movGL(uint32_t from, uint32_t to) {
        return put(0x0E).at(from).at(to);
    }
    // MOV:G #v, @to
    constexpr SeqH16 &movGW(uint16_t v, uint32_t to) {
        return put({0x0D, 0x72}).be16(v).at(to);
    }
    // MOV:Q #v, @to
    constexpr SeqH16 &movQB(uint8_t v, uint32_t to) {
        return put({0x1C, v}).at(to);
    }
    constexpr SeqH16 &movQW(uint8_t v, uint32_t to) {
        return put({0x1D, v}).at(to);
    }

    constexpr SeqH16 &icbn() { return put(InstH16::ICBN); }
    constexpr SeqH16 &dcbn() { return put(InstH16::DCBN); }
    constexpr SeqH16 &rte() { return put(0xF1); }
    // Back to the first byte: the displacement is from the end of the BRA.
    constexpr SeqH16 &braOrg() {
        const uint16_t back = -(size() + 3);
        return put(0x99).be16(back);
    }

private:
    // A 24-bit absolute address operand.
    constexpr SeqH16 &at(uint32_t addr) {
        return put({0x77, 0x00, uint8_t(addr >> 16)}).be16(addr);
    }
};

}  // namespace h16
}  // namespace debugger
#endif

// Local Variables:
// mode: c++
// c-basic-offset: 4
// tab-width: 4
// End:
// vim: set ft=cpp et ts=4 sw=4:
