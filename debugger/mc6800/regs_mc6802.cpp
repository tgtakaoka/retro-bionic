#include "regs_mc6802.h"
#include "pins_mc6800_base.h"
#include "seq_mc6800.h"

namespace debugger {
namespace mc6802 {

using mc6800::SeqMc6800;

namespace {
const char MC6802[] = "MC6802";
const char MB8870[] = "MB8870";
}  // namespace

const char *RegsMc6802::cpuName() const {
    if (_type == SW_MC6800)
        return MC6802;
    if (_type == SW_MB8861)
        return MB8870;
    return RegsMc6800::cpuName();
}

uint8_t RegsMc6802::internal_read(uint16_t addr) const {
    const auto LDAA = SeqMc6800().ldaa(addr);
    _pins->injectReads(LDAA.data(), LDAA.size(), 4);
    static constexpr auto STAA_8000 = SeqMc6800().staa(0x8000);
    _pins->injectReads(STAA_8000.data(), STAA_8000.size());
    uint8_t data;
    _pins->captureWrites(&data, sizeof(data));
    return data;
}

void RegsMc6802::internal_write(uint16_t addr, uint8_t data) const {
    const auto LDAA_STAA = SeqMc6800().ldaaImm(data).staa(addr);
    _pins->injectReads(LDAA_STAA.data(), LDAA_STAA.size(), 7);
}

}  // namespace mc6802
}  // namespace debugger

// Local Variables:
// mode: c++
// c-basic-offset: 4
// tab-width: 4
// End:
// vim: set ft=cpp et ts=4 sw=4:
