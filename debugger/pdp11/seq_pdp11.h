#ifndef __SEQ_PDP11_H__
#define __SEQ_PDP11_H__

#include "inst_pdp11.h"
#include "seq.h"

namespace debugger {
namespace pdp11 {

struct SeqPdp11 final : Seq<SeqPdp11, uint16_t, 28> {
    // MOV #v, Rn
    constexpr SeqPdp11 &movImm(uint8_t reg, uint16_t v) {
        return put({InstPdp11::movImm(reg), v});
    }
    // MOV Rn, @#to
    constexpr SeqPdp11 &movAbs(uint8_t reg, uint16_t to) {
        return put({InstPdp11::movAbs(reg), to});
    }
    // MOV @#from, @#to
    constexpr SeqPdp11 &movAbsAbs(uint16_t from, uint16_t to) {
        return put({InstPdp11::MOV_ABS_ABS, from, to});
    }
    // MOV @#from, -(SP)
    constexpr SeqPdp11 &movAbsPush(uint16_t from) {
        return put({InstPdp11::MOV_ABS_PUSH, from});
    }
    // BIC #v, (SP)
    constexpr SeqPdp11 &bicImmSp(uint16_t v) {
        return put({InstPdp11::BIC_IMM_SP, v});
    }
    // BIS #v, (SP)
    constexpr SeqPdp11 &bisImmSp(uint16_t v) {
        return put({InstPdp11::BIS_IMM_SP, v});
    }
    // MFPS @#to
    constexpr SeqPdp11 &mfps(uint16_t to) {
        return put({InstPdp11::MFPS_ABS, to});
    }

    // JMP @#to
    constexpr SeqPdp11 &jmp(uint16_t to) {
        return put({InstPdp11::JMP_ABS, to});
    }
    constexpr SeqPdp11 &rti() { return put(InstPdp11::RTI); }
    constexpr SeqPdp11 &rtt() { return put(InstPdp11::RTT); }

    constexpr SeqPdp11 &setd() { return put(InstPdp11::SETD); }
    // LDFPS @#from
    constexpr SeqPdp11 &ldfps(uint16_t from) {
        return put({InstPdp11::LDFPS_ABS, from});
    }
    // STFPS @#to
    constexpr SeqPdp11 &stfps(uint16_t to) {
        return put({InstPdp11::STFPS_ABS, to});
    }
    // LDD @#from, ACn: AC0-AC3
    constexpr SeqPdp11 &ldd(uint8_t ac, uint16_t from) {
        return put({InstPdp11::lddAbs(ac), from});
    }
    // STD ACn, @#to: AC0-AC3
    constexpr SeqPdp11 &std(uint8_t ac, uint16_t to) {
        return put({InstPdp11::stdAbs(ac), to});
    }
    // LDD ACn, AC0 and STD AC0, ACn: AC4 or AC5
    constexpr SeqPdp11 &lddAc0(uint8_t ac) {
        return put(InstPdp11::LDD_AC4 + (ac - 4));
    }
    constexpr SeqPdp11 &stdAc0(uint8_t ac) {
        return put(InstPdp11::STD_AC4 + (ac - 4));
    }
};

}  // namespace pdp11
}  // namespace debugger
#endif

// Local Variables:
// mode: c++
// c-basic-offset: 4
// tab-width: 4
// End:
// vim: set ft=cpp et ts=4 sw=4:
