#ifndef __INST_MC68HC08_H__
#define __INST_MC68HC08_H__

#include "inst_mc6805.h"

namespace debugger {
namespace mc68hc08 {

/**
 * The bus cycles of each MC68HC08 instruction, one letter a cycle, as in
 * mc68hc08.txt: p program fetch, P the fetch of the next opcode, r data
 * read, w data write, s push, u pull, v vector fetch, d dummy read.
 */
struct InstMc68HC08 final : mc6805::InstMc6805 {
    static constexpr uint8_t PREFIX = 0x9E;
    static constexpr uint8_t WAIT = 0x8F;
    static constexpr uint8_t STOP = 0x8E;
    static constexpr auto RESET_VEC = UINT16_C(0xFFFE);
    // An interrupt makes SWI's cycles.
    static constexpr const char *INTERRUPT = "psssssvvP";
    // A reset reads its vector, then fetches the first opcode.
    static constexpr const char *RESET = "vvP";

    // The cycles of |opc|, or of the second byte |opc| after PREFIX;
    // nullptr for an undefined opcode.
    static const char *cycles(uint8_t opc);
    static const char *cycles9E(uint8_t opc);

    bool isStop(uint8_t inst) const override { return inst == STOP; }

protected:
    const uint8_t *table() const override;
};

}  // namespace mc68hc08
}  // namespace debugger
#endif

// Local Variables:
// mode: c++
// c-basic-offset: 4
// tab-width: 4
// End:
// vim: set ft=cpp et ts=4 sw=4:
