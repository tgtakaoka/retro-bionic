#include "regs_mc6801.h"
#include "debugger.h"
#include "pins_mc6800_base.h"
#include "seq_mc6800.h"

namespace debugger {
namespace mc6801 {

using mc6800::SeqMc6800;

/**
 * MC6801 or HD6301: $18 is ABA on the MC6801, leaving A=$00, and XGDX on
 * the HD6301, leaving A=hi(X)=$FF.
 */

SoftwareType RegsMc6801::checkSoftwareType() {
    static constexpr auto DETECT_6301 = SeqMc6800()
                                                .ldx(0xFFFF)
                                                .ldabImm(0xFF)
                                                .ldaaImm(0x01)
                                                .xgdx()  // ABA on the MC6801
                                                .staa(0x0100);
    _pins->injectReads(DETECT_6301.data(), DETECT_6301.size());
    uint8_t a;
    _pins->captureWrites(&a, sizeof(a));
    _type = (a == 0) ? SW_MC6801 : SW_HD6301;
    return _type;
}

void RegsMc6801::helpRegisters() const {
    cli.println("?Reg: PC SP X A B D CC");
}

constexpr const char *REGS16[] = {
        "PC",  // 4
        "SP",  // 5
        "X",   // 6
        "D",   // 7
};

const Regs::RegList *RegsMc6801::listRegisters(uint_fast8_t n) const {
    static constexpr RegList REG_6801 = {REGS16, 4, 4, UINT16_MAX};
    if (n == 0)
        return RegsMc6800::listRegisters(n);
    return n == 1 ? &REG_6801 : nullptr;
}

bool RegsMc6801::setRegister(uint_fast8_t reg, uint32_t value) {
    if (reg == 7) {
        _d(value);
        return false;
    }
    return RegsMc6800::setRegister(reg, value);
}

}  // namespace mc6801
}  // namespace debugger

// Local Variables:
// mode: c++
// c-basic-offset: 4
// tab-width: 4
// End:
// vim: set ft=cpp et ts=4 sw=4:
