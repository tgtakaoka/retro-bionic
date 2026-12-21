#include "regs_ins8060.h"
#include "debugger.h"
#include "pins_ins8060.h"
#include "seq_ins8060.h"

namespace debugger {
namespace ins8060 {
namespace {
static constexpr char line[] =
        "PC=xxxx P1=xxxx P2=xxxx P3=xxxx E=xx A=xx S=CVBAI210";
//       0123456789012345678901234567890123456789012345678901
}  // namespace

RegsIns8060::RegsIns8060(PinsIns8060 *pins) : _pins(pins), _buffer(line) {}

void RegsIns8060::print() const {
    _buffer.hex16(3, _pc());
    _buffer.hex16(11, _p1());
    _buffer.hex16(19, _p2());
    _buffer.hex16(27, _p3());
    _buffer.hex8(34, _e);
    _buffer.hex8(39, _a);
    _buffer.bits(44, _s, 0x80, line + 44);
    cli.println(_buffer);
    _pins->idle();
}

void RegsIns8060::save() {
    // A goes first, before LDE overwrites it; CSA before DINT keeps IE in
    // S. The first write's address is the saved PC. XPAL/XPAH swap A into
    // each pointer; restore() reloads them.
    static constexpr auto ST_ALL = SeqIns8060()
                                           .st(-2)
                                           .lde()
                                           .st(-1)
                                           .csa()
                                           .st(-1)
                                           .dint()
                                           .xpal(1)
                                           .st(-1)
                                           .xpah(1)
                                           .st(-1)
                                           .xpal(2)
                                           .st(-1)
                                           .xpah(2)
                                           .st(-1)
                                           .xpal(3)
                                           .st(-1)
                                           .xpah(3)
                                           .st(-1);
    uint8_t buffer[9];
    _pins->captureWrites(
            ST_ALL.data(), ST_ALL.size(), &_pc(), buffer, sizeof(buffer));
    _a = buffer[0];
    _e = buffer[1];
    _s = buffer[2];
    _p1() = le16(buffer + 3);
    _p2() = le16(buffer + 5);
    _p3() = le16(buffer + 7);
}

void RegsIns8060::restorePtr(uint8_t n, uint16_t val) const {
    const auto LD_PTR = SeqIns8060().ldi(lo(val)).xpal(n).ldi(hi(val)).xpah(n);
    _pins->execInst(LD_PTR.data(), LD_PTR.size());
}

void RegsIns8060::restore() {
    const auto LD_SE = SeqIns8060().ldi(_s).cas().ldi(_e).xae();
    _pins->execInst(LD_SE.data(), LD_SE.size());
    restorePtr(3, _p3());
    restorePtr(2, _p2());
    // XPPC P1 loads PC; the 8 bytes restoring P1 and A then advance it.
    const auto pc = _addr(_pc(), _pc() - 8);
    restorePtr(1, pc);
    static constexpr auto XPPC_P1 = SeqIns8060().xppc(1);
    _pins->execInst(XPPC_P1.data(), XPPC_P1.size());
    restorePtr(1, _p1());
    const auto LD_A = SeqIns8060().ldi(_a);
    _pins->execInst(LD_A.data(), LD_A.size());
}

void RegsIns8060::helpRegisters() const {
    cli.println("?Reg: PC P1 P2 P3 A E S");
}

constexpr const char *REGS8[] = {
        "A",  // 1
        "E",  // 2
        "S",  // 3
};
constexpr const char *REGS16[] = {
        "PC",  // 4
        "P1",  // 5
        "P2",  // 6
        "P3",  // 7
};

const Regs::RegList *RegsIns8060::listRegisters(uint_fast8_t n) const {
    static constexpr RegList REG_LIST[] = {
            {REGS8, 3, 1, UINT8_MAX},
            {REGS16, 4, 4, UINT16_MAX},
    };
    return n < 2 ? &REG_LIST[n] : nullptr;
}

bool RegsIns8060::setRegister(uint_fast8_t reg, uint32_t value) {
    switch (reg) {
    default:
        _ptr[reg - 4] = value;
        return reg == 4;
    case 1:
        _a = value;
        break;
    case 2:
        _e = value;
        break;
    case 3:
        _s = value;
        break;
    }
    return false;
}

}  // namespace ins8060
}  // namespace debugger

// Local Variables:
// mode: c++
// c-basic-offset: 4
// tab-width: 4
// End:
// vim: set ft=cpp et ts=4 sw=4:
