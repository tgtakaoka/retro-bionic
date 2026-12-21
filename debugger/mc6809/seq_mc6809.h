#ifndef __SEQ_MC6809_H__
#define __SEQ_MC6809_H__

#include "inst_mc6809.h"
#include "seq.h"

namespace debugger {
namespace mc6809 {

/**
 * Of the MC6809 and HD6309, one byte for each bus cycle to inject. The
 * comments are the bus cycles of the instruction.
 */
struct SeqMc6809 final : Seq<SeqMc6809, uint8_t, 20> {
    // 1:N ; |next| is the opcode that follows, read here and dropped
    constexpr SeqMc6809 &clrb(uint8_t next) { return put({0x5F, next}); }
    // 1:2:3:B
    constexpr SeqMc6809 &stb(uint16_t addr) { return put(0xF7).be16(addr); }
    constexpr SeqMc6809 &lds(uint16_t v) { return put({0x10, 0xCE}).be16(v); }
    // 1:2:N
    constexpr SeqMc6809 &andcc(uint8_t v) { return put({0x1C, v}); }

    // MC6809: 1:N:R:r:r:r:r:r:r:r:r:r:r:r:X
    // HD6309: 1:N:R:r:r:r:r:r:r:r:r:r:r:r:r:r:X (native)
    // The pulls follow it.
    constexpr SeqMc6809 &rti() {
        return put({InstMc6809::RTI, InstMc6809::NOP});
    }
    constexpr SeqMc6809 &pull(uint8_t v) { return put(v); }
    constexpr SeqMc6809 &pull16(uint16_t v) { return be16(v); }

    // The HD6309's
    // COMD ; 1:2:N ; |next| is the opcode that follows, read here and dropped
    // NOP  ; 1:x:x (MC6809)
    constexpr SeqMc6809 &comd(uint8_t next) { return put({0x10, 0x43, next}); }
    constexpr SeqMc6809 &ldmd(uint8_t v) { return put({0x11, 0x3D, v}); }
    // 1:2:3:4
    constexpr SeqMc6809 &ldw(uint16_t v) { return put({0x10, 0x86}).be16(v); }
    // 1:2:3:4:x:B:b
    // 1:2:3:4:B:b   (native)
    constexpr SeqMc6809 &stw(uint16_t addr) {
        return put({0x10, 0xB7}).be16(addr);
    }
    // 1:2:x:x:x:x
    // 1:2:x:x     (native)
    constexpr SeqMc6809 &tfrVW() { return put({0x1F, 0x76}); }
    constexpr SeqMc6809 &tfrWV() { return put({0x1F, 0x67}); }
};

}  // namespace mc6809
}  // namespace debugger
#endif

// Local Variables:
// mode: c++
// c-basic-offset: 4
// tab-width: 4
// End:
// vim: set ft=cpp et ts=4 sw=4:
