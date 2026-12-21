#ifndef __INST_NS32016_H__
#define __INST_NS32016_H__

#include <stdint.h>

namespace debugger {
namespace ns32016 {

struct InstNs32016 {
    static constexpr uint8_t BPT = 0xF2;
    static constexpr uint8_t NOP = 0xA2;
    static constexpr uint8_t WAIT = 0xB2;
    static constexpr uint8_t BR = 0xEA;  // BR disp, from its own first byte
    static constexpr uint8_t RETT = 0x42;
    static constexpr uint8_t RETI = 0x52;

    // SPRi PSR or UPSR; its destination is R0-R7 or else memory.
    static constexpr bool storesPsr(uint8_t lo, uint8_t hi) {
        return (lo & 0x7C) == 0x2C && (procReg(lo, hi) == 0 || procReg(lo, hi) == 13);
    }
    static constexpr uint8_t procReg(uint8_t lo, uint8_t hi) {
        return ((hi & 7) << 1) | (lo >> 7);
    }
    // procReg()'s registers.
    static constexpr uint8_t REG_FP = 8;
    static constexpr uint8_t REG_SP = 9;
    static constexpr uint8_t REG_SB = 10;
    static constexpr uint8_t REG_PSR = 13;
    static constexpr uint8_t REG_INTBASE = 14;
    static constexpr uint8_t REG_MOD = 15;
    static constexpr uint8_t dest(uint8_t hi) { return hi >> 3; }
    // The bits a trace sets in what it stores: a byte has no P.
    static constexpr uint16_t traceBits(uint8_t lo) {
        return (lo & 3) ? (PSR_T | PSR_P) : PSR_T;
    }

    static constexpr uint16_t PSR_T = 0x0002;
    static constexpr uint16_t PSR_U = 0x0100;
    static constexpr uint16_t PSR_S = 0x0200;
    static constexpr uint16_t PSR_P = 0x0400;
    static constexpr uint16_t PSR_I = 0x0800;
    // What a trap clears: P, S, U and T.
    static constexpr uint16_t PSR_TRAP = 0x0702;

    // The debugger's trap handler: a trap's program base is answered so
    // its handler lands here, and the CPU parks on the handler's fetch.
    static constexpr uint32_t PARK_PC = 0xFFF000;
    // The trap frame: return PC, MOD and PSR, below the stack pointer.
    static constexpr uint8_t FRAME_BYTES = 8;
    static constexpr uint32_t ADDR_MASK = 0xFFFFFF;
};

}  // namespace ns32016
}  // namespace debugger
#endif /* __INST_NS32016_H__ */

// Local Variables:
// mode: c++
// c-basic-offset: 4
// tab-width: 4
// End:
// vim: set ft=cpp et ts=4 sw=4:
