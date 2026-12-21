#include "regs_mc68hc08.h"
#include "debugger.h"
#include "mems_mc6805.h"
#include "pins_mc6805.h"
#include "seq_mc6805.h"

namespace debugger {
namespace mc68hc08 {

using mc6805::SeqMc6805;

namespace {
//                   0123456789012345678901234567890123456789
const char line[] = "PC=xxxx SP=xxxx HX=xxxx A=xx CC=V__HINZC";
}  // namespace

RegsMc68HC08::RegsMc68HC08(mc6805::PinsMc6805 *pins)
    : RegsMc6805("MC68HC08", pins), _h(0) {
    _buffer.set(line);
}

void RegsMc68HC08::print() const {
    _buffer.hex16(3, _pc);
    _buffer.hex16(11, _sp);
    _buffer.hex8(19, _h);
    _buffer.hex8(21, _x);
    _buffer.hex8(26, _a);
    _buffer.bits(32, _cc, 0x80, line + 32);
    cli.println(_buffer);
}

// Out of reset the CPU fetches from 1000 (RegsMc6805::reset()). Then the
// bus is set up for the debugger: no wait states, so every bus cycle is
// four OSC1 periods, and internal read visibility, so every cycle shows
// on REB or WEB. Until IRV is on, internal cycles make no strobe; the
// trailing NOP ends the injection at an opcode fetch either way.
void RegsMc68HC08::reset() {
    RegsMc6805::reset();
    static constexpr auto SETUP =
            SeqMc6805()
                    .clr(0x3C)      // EBICS: no wait states
                    .bset(7, 0x06)  // DDRC MCLKEN: bus clock on PTC2/MCLK
                    .bset(6, 0x3B)  // EBIC IRV: internal cycles visible
                    .nop();
    _pins->injectReads(SETUP.data(), SETUP.size(), 0);
}

// PSHH pushes H; AIS #1 drops it again. The push comes between AIS's
// opcode and its operand.
void RegsMc68HC08::saveH() {
    static constexpr auto PSHH = SeqMc6805().pshh().ais(1);
    static constexpr auto OPERAND = PSHH.size() - 1;
    _pins->injectReads(PSHH.data(), OPERAND, 0);
    _pins->captureWrites(&_h, sizeof(_h));
    _pins->injectReads(PSHH.data() + OPERAND, 1, 0);
}

void RegsMc68HC08::save() {
    RegsMc6805::save();
    saveH();
}

void RegsMc68HC08::restore() {
    // A write to COPCTL clears the COP counter: every run starts a full
    // COP period. The write is captured, so the reset vector stays.
    static constexpr auto STA_COPCTL = SeqMc6805().sta(0xFFFF);
    _pins->injectReads(STA_COPCTL.data(), STA_COPCTL.size(), 0);
    uint8_t copctl;
    _pins->captureWrites(&copctl, sizeof(copctl), true);
    // TXS sets SP to HX-1, below the frame RegsMc6805::restore() builds.
    const auto SP_HX = SeqMc6805().ldhx(_sp - 4).txs().ldhx(uint16(_h, _x));
    _pins->injectReads(SP_HX.data(), SP_HX.size(), 0);
    RegsMc6805::restore();
}

void RegsMc68HC08::captureExtra(uint16_t pc) {
    RegsMc6805::captureExtra(pc);
    saveH();
}

void RegsMc68HC08::helpRegisters() const {
    cli.println("?Reg: PC SP HX H X A CC");
}

constexpr const char *REGS8[] = {
        "H",  // 5
};

constexpr const char *REGS16[] = {
        "SP",  // 6
        "HX",  // 7
};

const Regs::RegList *RegsMc68HC08::listRegisters(uint_fast8_t n) const {
    static constexpr RegList REG_8{REGS8, 1, 5, UINT8_MAX};
    static constexpr RegList REG_16{REGS16, 2, 6, UINT16_MAX};
    if (n == 2)
        return &REG_8;
    if (n == 3)
        return &REG_16;
    return RegsMc6805::listRegisters(n);
}

bool RegsMc68HC08::setRegister(uint_fast8_t reg, uint32_t value) {
    switch (reg) {
    case 5:
        _h = value;
        return false;
    case 6:
        _sp = value;
        return false;
    case 7:
        _h = hi(value);
        _x = lo(value);
        return false;
    default:
        return RegsMc6805::setRegister(reg, value);
    }
}

}  // namespace mc68hc08
}  // namespace debugger

// Local Variables:
// mode: c++
// c-basic-offset: 4
// tab-width: 4
// End:
// vim: set ft=cpp et ts=4 sw=4:
