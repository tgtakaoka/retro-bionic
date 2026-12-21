#include "regs_cp1610.h"
#include "debugger.h"
#include "mems_cp1610.h"
#include "pins_cp1610.h"
#include "seq_cp1610.h"

namespace debugger {
namespace cp1600 {
namespace {
// clang-format off
//                              1         2         3         4         5         6
//                    0123456789012345678901234567890123456789012345678901234567890123456789
const char line[] = "R0=xxxx R1=xxxx R2=xxxx R3=xxxx R4=xxxx R5=xxxx SP=xxxx PC=xxxx SZOC I";
// clang-format on
constexpr char SW_BITS[] = "SZOC";
}  // namespace

RegsCp1610::RegsCp1610(PinsCp1610 *pins, MemsCp1610 *mems)
    : _pins(pins), _mems(mems), _buffer(line) {}

const char *RegsCp1610::cpu() const {
    return "CP1600";
}

const char *RegsCp1610::cpuName() const {
    return "CP1610";
}

void RegsCp1610::print() const {
    for (auto i = 0; i < 8; ++i)
        _buffer.hex16(i * 8 + 3, _r[i]);
    _buffer.bits(64, _sw, 0x80, SW_BITS);
    _buffer[69] = _intff ? 'I' : '_';
    cli.println(_buffer);
}

void RegsCp1610::reset() {
    for (auto &r : _r)
        r = 0;
    _sw = 0;
    _intff = false;  // #MSYNC disables interrupt
}

void RegsCp1610::save() {
    static constexpr auto SAVE = SeqCp1610()
                                         .mvo(0, 0)
                                         .gswd(0)
                                         .mvo(0, 0)
                                         .mvo(1, 0)
                                         .mvo(2, 0)
                                         .mvo(3, 0)
                                         .mvo(4, 0)
                                         .mvo(5, 0)
                                         .mvo(6, 0);
    uint16_t buf[8];
    _r[PC] = _pins->injectInsts(SAVE.data(), SAVE.size(), buf, 8);
    _r[0] = buf[0];
    _sw = buf[1] & 0xF0;
    for (auto i = 1; i <= SP; ++i)
        _r[i] = buf[i + 1];
    _intff = _pins->probeIntff();
}

void RegsCp1610::restore() {
    auto RESTORE = SeqCp1610()
                           .mvii(_sw, 0)
                           .rswd(0)
                           .mvii(_r[0], 0)
                           .mvii(_r[1], 1)
                           .mvii(_r[2], 2)
                           .mvii(_r[3], 3)
                           .mvii(_r[4], 4)
                           .mvii(_r[5], 5)
                           .mvii(_r[SP], 6);
    if (_intff) {
        RESTORE.je(_r[PC]);
    } else {
        RESTORE.jd(_r[PC]);
    }
    _pins->resumeInsts(RESTORE.data(), RESTORE.size());
}

void RegsCp1610::helpRegisters() const {
    cli.println(F("?Reg: R0~R7 SP PC SW IE"));
}

constexpr const char *REGS16[] = {
        "R0",  // 1
        "R1",  // 2
        "R2",  // 3
        "R3",  // 4
        "R4",  // 5
        "R5",  // 6
        "R6",  // 7
        "R7",  // 8
        "SP",  // 9
        "PC",  // 10
};

constexpr const char *REGS8[] = {
        "SW",  // 11
};

constexpr const char *REGS1[] = {
        "IE",  // 12
};

const Regs::RegList *RegsCp1610::listRegisters(uint_fast8_t n) const {
    static constexpr RegList CP1610_LIST[] = {
            {REGS16, 10, 1, UINT16_MAX},
            {REGS8, 1, 11, UINT8_MAX},
            {REGS1, 1, 12, 1},
    };
    return n < 3 ? &CP1610_LIST[n] : nullptr;
}

bool RegsCp1610::setRegister(uint_fast8_t reg, uint32_t value) {
    if (reg <= 8) {
        _r[reg - 1] = value;
    } else if (reg <= 10) {
        _r[reg - 9 + SP] = value;
    } else if (reg == 11) {
        _sw = value & 0xF0;
    } else {
        _intff = value != 0;
    }
    return reg == 8 || reg == 10;  // R7/PC
}

}  // namespace cp1600
}  // namespace debugger

// Local Variables:
// mode: c++
// c-basic-offset: 4
// tab-width: 4
// End:
// vim: set ft=cpp et ts=4 sw=4:
