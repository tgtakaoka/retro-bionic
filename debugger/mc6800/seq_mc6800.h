#ifndef __SEQ_MC6800_H__
#define __SEQ_MC6800_H__

#include "inst_mc6800.h"
#include "seq.h"

namespace debugger {
namespace mc6800 {

/**
 * Of the MC6800 family, one byte for each bus cycle to inject. The comments
 * are the bus cycles of the instruction.
 */
struct SeqMc6800 final : Seq<SeqMc6800, uint8_t, 16> {
    // 1:2
    constexpr SeqMc6800 &ldaaImm(uint8_t v) { return put({0x86, v}); }
    constexpr SeqMc6800 &ldabImm(uint8_t v) { return put({0xC6, v}); }
    // 1:2:3
    constexpr SeqMc6800 &ldx(uint16_t v) { return put(0xCE).be16(v); }
    constexpr SeqMc6800 &lds(uint16_t v) { return put(0x8E).be16(v); }

    // 1:2:3:A
    constexpr SeqMc6800 &ldaa(uint16_t addr) { return put(0xB6).be16(addr); }
    // 1:2:3:n:B
    // 1:2:3:B   (MC6801/HD6301/MC68HC11)
    constexpr SeqMc6800 &staa(uint16_t addr) { return put(0xB7).be16(addr); }
    // 1:2:3:n:B:b
    constexpr SeqMc6800 &stx(uint16_t addr) { return put(0xFF).be16(addr); }

    // CPX disp,X ; 1:2:n:n:R:r
    // ADX #disp  ; 1:2:n:n     (MB8861)
    constexpr SeqMc6800 &cpxX(uint8_t disp) { return put({0xEC, disp}); }
    // XGDX ; 1:x (HD6301)
    // ABA  ; 1:N (what $18 does on the MC6801)
    constexpr SeqMc6800 &xgdx() { return put({0x18, NOP}); }
    // 1:N
    constexpr SeqMc6800 &nop() { return put({NOP, NOP}); }

    // 1:N:n:R:r:r:r:r:r:r
    // 1:N:n:R:r:r:r:r:r:r:r:r  (MC68HC11)
    // The pulls follow it.
    constexpr SeqMc6800 &rti() { return put({ArchMc6800::RTI, 0, 0}); }
    constexpr SeqMc6800 &pull(uint8_t v) { return put(v); }
    constexpr SeqMc6800 &pull16(uint16_t v) { return be16(v); }

private:
    static constexpr auto NOP = ArchMc6800::NOP;
};

}  // namespace mc6800
}  // namespace debugger
#endif

// Local Variables:
// mode: c++
// c-basic-offset: 4
// tab-width: 4
// End:
// vim: set ft=cpp et ts=4 sw=4:
