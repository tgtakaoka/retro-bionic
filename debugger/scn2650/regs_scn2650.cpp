#include "regs_scn2650.h"
#include "debugger.h"
#include "pins_scn2650.h"
#include "seq_scn2650.h"

namespace debugger {
namespace scn2650 {
namespace {
//                              1         2         3         4
//                    012345678901234567890123456789012345678901234567
const char line1[] = "PC=xxxx PSU=SFI12### PSL=##D#WVLC SP=x CC=x RS=x";
const char line2[] = "R0=xx R1=xx R2=xx R3=xx (R1=xx R2=xx R3=xx)";
}  // namespace

RegsScn2650::RegsScn2650(PinsScn2650 *pins)
    : _pins(pins), _buffer1(line1), _buffer2(line2) {}

const char *RegsScn2650::cpu() const {
    return "2650";
}

void RegsScn2650::print() const {
    _buffer1.hex16(3, _pc);
    _buffer1.bits(12, _psu, 0x80, line1 + 12);
    _buffer1.bits(25, _psl, 0x80, line1 + 25);
    _buffer1[31] = (_psl & 2) ? 'L' : 'A';  // Logic or Arithmetic
    _buffer1.hex4(37, _psu & 7);            // Stack pointer
    static constexpr char cc[] = {'Z', 'P', 'N', '3'};
    _buffer1[42] = cc[_psl >> 6];  // Condition code
    _buffer1.hex1(47, rs());       // Register select
    cli.println(_buffer1);
    _buffer2.hex8(3, _r0);
    const auto bank = rs();
    for (auto n = 0; n < 3; ++n) {
        _buffer2.hex8(n * 6 + 9, _r[bank][n]);
        _buffer2.hex8(n * 6 + 28, _r[1 - bank][n]);
    }
    cli.println(_buffer2);
    _pins->idle();
}

void RegsScn2650::setRs(uint8_t rs) const {
    constexpr uint8_t RS = 0x10;
    const auto SET_RS = rs ? SeqScn2650().ppsl(RS) : SeqScn2650().cpsl(RS);
    _pins->execInst(SET_RS.data(), SET_RS.size());
}

void RegsScn2650::saveRegs(uint8_t *regs) const {
    static constexpr auto SAVE = SeqScn2650().strr(1).strr(2).strr(3);
    _pins->captureWrites(SAVE.data(), SAVE.size(), nullptr, regs, 3);
}

void RegsScn2650::restoreRegs(const uint8_t *regs) const {
    const auto RESTORE =
            SeqScn2650().lodi(1, regs[0]).lodi(2, regs[1]).lodi(3, regs[2]);
    _pins->execInst(RESTORE.data(), RESTORE.size());
}

void RegsScn2650::save() {
    constexpr uint8_t II = 0x20;  // LPSU restores it
    static constexpr auto SAVE_R0PS =
            SeqScn2650().strr(0).spsl().strr(0).spsu().strr(0).ppsu(II);
    uint8_t buffer[3];
    _pins->captureWrites(
            SAVE_R0PS.data(), SAVE_R0PS.size(), &_pc, buffer, sizeof(buffer));
    _r0 = buffer[0];
    _psl = buffer[1];
    _psu = buffer[2];
    // R1-R3 of both banks, flipping RS to reach the other bank.
    saveRegs(_r[rs()]);
    setRs(1 - rs());
    saveRegs(_r[1 - rs()]);
    setRs(rs());
}

void RegsScn2650::restore() {
    restoreRegs(_r[rs()]);
    setRs(1 - rs());
    restoreRegs(_r[1 - rs()]);
    setRs(rs());
    const auto RESTORE = SeqScn2650()
                                 .lodi(0, _psu)
                                 .lpsu()
                                 .lodi(0, _r0)
                                 .ppsl(_psl)   // PSL's one bits
                                 .cpsl(~_psl)  // and its zero bits
                                 .bcta(_pc);
    _pins->execInst(RESTORE.data(), RESTORE.size());
}

void RegsScn2650::helpRegisters() const {
    cli.println("?Reg: PC PSU/PSL RS CC R0~R3");
}

constexpr const char *REGS1[] = {
        "RS",  // 1
};
constexpr const char *REGS2[] = {
        "CC",  // 2
};
constexpr const char *REGS8[] = {
        "R0",   // 3
        "R1",   // 4
        "R2",   // 5
        "R3",   // 6
        "PSU",  // 7
        "PSL",  // 8
};
constexpr const char *REGS15[] = {
        "PC",  // 9
};

const Regs::RegList *RegsScn2650::listRegisters(uint_fast8_t n) const {
    static constexpr RegList REG_LIST[] = {
            {REGS1, 1, 1, 1},
            {REGS2, 1, 2, 0x3},
            {REGS8, 6, 3, UINT8_MAX},
            {REGS15, 1, 9, 0x7FFF},
    };
    return n < 4 ? &REG_LIST[n] : nullptr;
}

bool RegsScn2650::setRegister(uint_fast8_t reg, uint32_t value) {
    switch (reg) {
    case 9:
        _pc = value;
        return true;
    case 7:
        _psu = value;
        break;
    case 2:
        value <<= 6;
        value |= _psl & 0x3F;
        // Fall-through
    case 8:
        _psl = value;
        break;
    case 1:
        if (value)
            _psl |= 0x10;
        else
            _psl &= ~0x10;
        break;
    case 3:
        _r0 = value;
        break;
    default:
        _r[rs()][reg - 4] = value;
        break;
    }
    return false;
}

}  // namespace scn2650
}  // namespace debugger

// Local Variables:
// mode: c++
// c-basic-offset: 4
// tab-width: 4
// End:
// vim: set ft=cpp et ts=4 sw=4:
