#include "regs_i8048.h"
#include "debugger.h"
#include "inst_i8048.h"
#include "pins_i8048.h"
#include "seq_i8048.h"

namespace debugger {
namespace i8048 {

namespace {
const char I8039[] = "i8039";
const char MSM80C39[] = "MSM80C39";
//                              1         2         3         4
//                    0123456789012345678901234567890123456789012345678
const char line1[] = "PC=xxx MB=x PSW=CAFB#### F0=x F1=x SP=x BS=x A=xx";
const char line2[] = "R0=xx R1=xx R2=xx R3=xx R4=xx R5=xx R6=xx R7=xx";
}  // namespace

RegsI8048::RegsI8048(PinsI8048 *pins)
    : _pins(pins), _buffer1(line1), _buffer2(line2) {}

const char *RegsI8048::cpu() const {
    return _pins->softwareType() == SW_I8048 ? I8039 : MSM80C39;
}

const char *RegsI8048::cpuName() const {
    return _pins->softwareType() == SW_I8048 ? P8039 : MSM80C39;
}

void RegsI8048::print() const {
    _buffer1.hex12(3, _pc);
    _buffer1.hex1(10, _mb);
    _buffer1.bits(16, _psw, 0x80, line1 + 16);
    _buffer1.hex1(28, _psw & f0);
    _buffer1.hex1(33, _f1);
    _buffer1.hex4(38, _psw & sp);
    _buffer1.hex1(43, _psw & bs);
    _buffer1.hex8(47, _a);
    cli.println(_buffer1);
    for (auto i = 0; i < 8; ++i)
        _buffer2.hex8(3 + i * 6, _r[i]);
    cli.println(_buffer2);
    _pins->idle();
}

void RegsI8048::save() {
    static constexpr auto SAVE = SeqI8048().movxAtR0A().movAPsw().movxAtR0A();
    uint8_t buffer[2];
    _pins->captureWrites(
            SAVE.data(), SAVE.size(), &_pc, buffer, sizeof(buffer));
    _a = buffer[0];
    _psw = buffer[1];
    // JMP takes PC bit 11 from the MB flag, and JF1 jumps only when F1 is
    // set, so the fetch addresses that follow reveal both flags.
    _pins->cycle(InstI8048::JMP(_pc));
    _pins->cycle(0);
    const auto mb = _pins->cycle(InstI8048::JF1);
    _mb = (mb->addr & 0x800) != 0;
    _pins->cycle(mb->addr + 10);
    const auto f1 = _pins->cycle(InstI8048::NOP);
    _f1 = (f1->addr == mb->addr + 10);
    save_r();
}

void RegsI8048::restore() {
    restore_r();
    auto RESTORE = SeqI8048().movA(_psw).movPswA().movA(_a).clrF1();
    if (_f1) {
        RESTORE.cplF1();
    } else {
        RESTORE.nop();
    }
    _pins->execInst(RESTORE.data(), RESTORE.size());
    restore_pc(_pc, _mb);
}

void RegsI8048::save_r() {
    for (auto i = 0; i < 8; ++i) {
        const auto SAVE = SeqI8048().movAR(i).movxAtR0A();
        _pins->captureWrites(SAVE.data(), SAVE.size(), nullptr, &_r[i], 1);
    }
}

void RegsI8048::restore_r() const {
    for (auto i = 0; i < 8; ++i)
        set_r(i, _r[i]);
}

void RegsI8048::restore_pc(uint16_t pc, uint8_t mb) const {
    // JMP takes PC bit 11 from the MB flag. The final SEL MB, fetched at
    // pc-1, restores the saved flag; incrementing never alters bit 11.
    const auto JUMP = SeqI8048().selMb(InstI8048::mb(pc)).jmp(pc - 1).selMb(mb);
    _pins->execInst(JUMP.data(), JUMP.size());
}

void RegsI8048::set_psw(uint8_t val) {
    _psw = val;
    set_rb(val & bs);
}

void RegsI8048::set_r(uint8_t no, uint8_t val) const {
    const auto SET = SeqI8048().movR(no, val);
    _pins->execInst(SET.data(), SET.size());
}

void RegsI8048::set_rb(uint8_t val) {
    if (val) {
        _psw |= bs;
    } else {
        _psw &= ~bs;
    }
    const auto SEL_RB = val ? SeqI8048().selRb1() : SeqI8048().selRb0();
    _pins->execInst(SEL_RB.data(), SEL_RB.size());
    save_r();  // reload R0~R7 from the new bank
}

// R0 is the pointer, so R0 itself is the saved copy.
uint8_t RegsI8048::read_internal(uint8_t addr) const {
    if (addr == r_base())
        return _r[0];
    const auto READ =
            SeqI8048().movR(0, addr).movAAtR0().movxAtR0A().movR(0, _r[0]);
    uint8_t data;
    _pins->captureWrites(
            READ.data(), READ.size(), nullptr, &data, sizeof(data));
    return data;
}

void RegsI8048::write_internal(uint8_t addr, uint8_t data) const {
    if (addr == r_base()) {
        set_r(0, data);
        return;
    }
    const auto WRITE = SeqI8048().movAR(0).movR(0, addr).movAtR0(data).movRA(0);
    _pins->execInst(WRITE.data(), WRITE.size());
}

void RegsI8048::helpRegisters() const {
    cli.println("?Reg: PC MB A R0~R7 PSW F0 F1 BS");
}

constexpr const char *REGS8[] = {
        "PSW",  // 1
        "A",    // 2
        "R0",   // 3
        "R1",   // 4
        "R2",   // 5
        "R3",   // 6
        "R4",   // 7
        "R5",   // 8
        "R6",   // 9
        "R7",   // 10
};
constexpr const char *REGS12[] = {
        "PC",  // 11
};
constexpr const char *REGS1[] = {
        "BS",  // 12
        "MB",  // 13
        "F0",  // 14
        "F1",  // 15
};

const Regs::RegList *RegsI8048::listRegisters(uint_fast8_t n) const {
    static constexpr RegList REG_LIST[] = {
            {REGS8, 10, 1, UINT8_MAX},
            {REGS12, 1, 11, 0xFFF},
            {REGS1, 4, 12, 1},
    };
    return n < 3 ? &REG_LIST[n] : nullptr;
}

bool RegsI8048::setRegister(uint_fast8_t reg, uint32_t value) {
    switch (reg) {
    case 1:
        set_psw(value);
        break;
    case 2:
        _a = value;
        break;
    case 11:
        _pc = value;
        return true;
    case 12:
        set_rb(value);
        break;
    case 13:
        _mb = value;
        break;
    case 14:
        if (value) {
            _psw |= f0;
        } else {
            _psw &= ~f0;
        }
        break;
    case 15:
        _f1 = value;
        break;
    default:
        _r[reg - 3] = value;
        set_r(reg - 3, value);
        break;
    }
    return false;
}

}  // namespace i8048
}  // namespace debugger

// Local Variables:
// mode: c++
// c-basic-offset: 4
// tab-width: 4
// End:
// vim: set ft=cpp et ts=4 sw=4:
