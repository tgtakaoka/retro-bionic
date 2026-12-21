#ifndef __SEQ_TMS370_H__
#define __SEQ_TMS370_H__

#include "seq.h"

namespace debugger {
namespace tms370 {

struct SeqTms370 final : Seq<SeqTms370, uint8_t, 28> {
    // The CPU fetches the opcode after a one-byte instruction twice, so
    // such an instruction takes |next|, that opcode.
    static constexpr uint8_t LDST = 0xF0;
    static constexpr uint8_t MOV_IMM_A = 0x22;
    static constexpr uint8_t MOV_IMM_B = 0x52;
    static constexpr uint8_t MOV_B_A = 0x62;
    static constexpr uint8_t MOV_A_MEM = 0x8B;

    constexpr SeqTms370 &pushSt(uint8_t next) { return put({0xFB, next}); }
    constexpr SeqTms370 &pushA(uint8_t next) { return put({0xB8, next}); }
    constexpr SeqTms370 &popA(uint8_t next) { return put({0xB9, next}); }
    constexpr SeqTms370 &stsp(uint8_t next) { return put({0xFE, next}); }
    constexpr SeqTms370 &ldsp(uint8_t next) { return put({0xFD, next}); }
    constexpr SeqTms370 &movBA(uint8_t next) { return put({MOV_B_A, next}); }

    constexpr SeqTms370 &ldst(uint8_t v) { return put({LDST, v}); }
    constexpr SeqTms370 &movImmA(uint8_t v) { return put({MOV_IMM_A, v}); }
    constexpr SeqTms370 &movImmB(uint8_t v) { return put({MOV_IMM_B, v}); }
    // MOV A, addr
    constexpr SeqTms370 &movATo(uint16_t addr) {
        return put(MOV_A_MEM).be16(addr);
    }
    // MOV addr, A
    constexpr SeqTms370 &movAFrom(uint16_t addr) {
        return put(0x8A).be16(addr);
    }
    // MOV Ps, A
    constexpr SeqTms370 &movAFromP(uint8_t ps) { return put({0x80, ps}); }
    // MOV #v, Pd
    constexpr SeqTms370 &movImmP(uint8_t v, uint8_t pd) {
        return put({0xF7, v, pd});
    }

    // Nothing follows it
    constexpr SeqTms370 &rti() { return put(0xFA); }
};

}  // namespace tms370
}  // namespace debugger
#endif

// Local Variables:
// mode: c++
// c-basic-offset: 4
// tab-width: 4
// End:
// vim: set ft=cpp et ts=4 sw=4:
