#include "regs_i8051.h"
#include "debugger.h"
#include "pins_i8051.h"

namespace debugger {
namespace i8051 {

namespace {
//                              1         2         3         4         5
//                    012345678901234567890123456789012345678901234567890
const char line1[] = "PC=xxxx SP=xx PSW=CA###V#P DPTR=xxxx B=xx A=xx RS=x";
const char line2[] = "R0=xx R1=xx R2=xx R3=xx R4=xx R5=xx R6=xx R7=xx";
}  // namespace

RegsI8051::RegsI8051(PinsI8051 *pins)
    : _pins(pins), _buffer1(line1), _buffer2(line2) {}

const char *RegsI8051::cpuName() const {
    if (_is8052)
        return _pins->isCmos() ? "P80C52" : "P8052";
    return _pins->isCmos() ? "P80C51" : "P8051";
}

// Timer 2's RCAP2L keeps what is written only on an 8052; the 8051 has
// no SFR there.
void RegsI8051::probe8052() {
    raw_write_internal(RCAP2L, 0x5A);
    const auto lo = raw_read_internal(RCAP2L);
    raw_write_internal(RCAP2L, 0xA5);
    const auto hi = raw_read_internal(RCAP2L);
    raw_write_internal(RCAP2L, 0);  // its reset value
    write_internal(ACC, _a);        // the reads went through A
    _is8052 = lo == 0x5A && hi == 0xA5;
}

void RegsI8051::print() const {
    _buffer1.hex16(3, _pc);
    _buffer1.hex8(11, _sp);
    _buffer1.bits(18, _psw, 0x80, line1 + 18);
    _buffer1.hex16(32, _dptr);
    _buffer1.hex8(39, _b);
    _buffer1.hex8(44, _a);
    _buffer1.hex4(50, rs());
    cli.println(_buffer1);
    for (auto i = 0; i < 8; ++i)
        _buffer2.hex8(3 + i * 6, _r[i]);
    cli.println(_buffer2);
    _pins->idle();
}

const uint8_t RegsI8051::SAVE_A[] = {
        0xF2,  // MOVX @R0, A
};

void RegsI8051::save() {
    // An interrupt's LCALL at the first fetch would feed it to its handler
    _pins->park();
    _pins->captureWrites(SAVE_A, sizeof(SAVE_A), &_pc, &_a, sizeof(_a));
    // PSW first: its parity flag follows A, which every later read
    // overwrites.
    _psw = raw_read_internal(PSW);
    _ie = raw_read_internal(IE);
    raw_write_internal(IE, _ie & ~IE_EA);
    _b = raw_read_internal(B);
    _sp = raw_read_internal(SP);
    _dptr = uint16(raw_read_internal(DPH), raw_read_internal(DPL));
    save_r();
}

void RegsI8051::save_r() {
    for (auto num = 0; num < 8; ++num)
        _r[num] = raw_read_internal(r_base() + num);
    write_internal(ACC, _a);  // the reads went through A
}

void RegsI8051::set_psw(uint8_t val) {
    write_internal(PSW, _psw = val);
    save_r();
}

void RegsI8051::set_rs(uint8_t val) {
    set_psw((_psw & ~0x18) | ((val & 3) << 3));
}

void RegsI8051::set_r(uint8_t num, uint8_t val) {
    write_internal(r_base() + num, _r[num] = val);
}

void RegsI8051::restore() {
    write_internal(DPH, hi(_dptr));
    write_internal(DPL, lo(_dptr));
    write_internal(SP, _sp);
    write_internal(PSW, _psw);
    write_internal(B, _b);
    write_internal(ACC, _a);
    // A write to IE holds off interrupts for one more instruction
    raw_write_internal(IE, _ie);
    // Two machine cycles fetch four bytes; the last is discarded.
    const uint8_t LJMP[] = {
            0x02, hi(_pc), lo(_pc), 0,  // LJMP _pc
    };
    _pins->execInst(LJMP, sizeof(LJMP));
}

uint8_t RegsI8051::raw_read_internal(uint8_t addr) const {
    uint8_t data;
    if (addr == ACC) {
        _pins->captureWrites(
                SAVE_A, sizeof(SAVE_A), nullptr, &data, sizeof(data));
    } else {
        const uint8_t READ[] = {
                0xE5, addr,  // MOV A, addr
                0xF2,        // MOVX @R0, A
        };
        _pins->captureWrites(READ, sizeof(READ), nullptr, &data, sizeof(data));
    }
    return data;
}

uint8_t RegsI8051::read_internal(uint8_t addr) const {
    if (addr == IE)
        return _ie;
    const auto data = raw_read_internal(addr);
    write_internal(ACC, _a);  // the read went through A
    return data;
}

void RegsI8051::write_internal(uint8_t addr, uint8_t data) const {
    if (addr == IE) {
        _ie = data;
        data &= ~IE_EA;
    }
    raw_write_internal(addr, data);
}

void RegsI8051::raw_write_internal(uint8_t addr, uint8_t data) const {
    if (addr == ACC) {
        const uint8_t WRITE_A[] = {
                0x74, data,  // MOV A, #data
        };
        _pins->execInst(WRITE_A, sizeof(WRITE_A));
    } else {
        // Padded to the four bytes its two machine cycles fetch.
        const uint8_t WRITE[] = {
                0x75, addr, data, data,  // MOV addr, #data
        };
        _pins->execInst(WRITE, sizeof(WRITE));
    }
}

void RegsI8051::helpRegisters() const {
    cli.println("?Reg: PC DPTR A B SP R0~R7 PSW F0~1 RS");
}

constexpr const char *REGS8[] = {
        "PSW",  // 1
        "A",    // 2
        "B",    // 3
        "R0",   // 4
        "R1",   // 5
        "R2",   // 6
        "R3",   // 7
        "R4",   // 8
        "R5",   // 9
        "R6",   // 10
        "R7",   // 11
        "SP",   // 12
};

constexpr const char *REGS16[] = {
        "PC",    // 13
        "DPTR",  // 14
};

constexpr const char *REGS2[] = {
        "RS",  // 15
};

constexpr const char *REGS1[] = {
        "F0",  // 16
        "F1",  // 17
};

const Regs::RegList *RegsI8051::listRegisters(uint_fast8_t n) const {
    static constexpr RegList REG_LIST[] = {
            {REGS8, 12, 1, UINT8_MAX},
            {REGS16, 2, 13, UINT16_MAX},
            {REGS2, 1, 15, 3},
            {REGS1, 2, 16, 1},
    };
    return n < 4 ? &REG_LIST[n] : nullptr;
}

bool RegsI8051::setRegister(uint_fast8_t reg, uint32_t value) {
    switch (reg) {
    case 1:
        set_psw(value);
        break;
    case 2:
        write_internal(ACC, _a = value);
        break;
    case 3:
        write_internal(B, _b = value);
        break;
    case 12:
        write_internal(SP, _sp = value);
        break;
    case 13:
        _pc = value;
        return true;
    case 14:
        _dptr = value;
        write_internal(DPL, lo(_dptr));
        write_internal(DPH, hi(_dptr));
        break;
    case 15:
        set_rs(value);
        break;
    case 16:
        _psw &= ~0x20;
        _psw |= (value << 5);
        break;
    case 17:
        _psw &= ~0x02;
        _psw |= (value << 1);
        break;
    default:
        set_r(reg - 4, value);
        break;
    }
    return false;
}

}  // namespace i8051
}  // namespace debugger

// Local Variables:
// mode: c++
// c-basic-offset: 4
// tab-width: 4
// End:
// vim: set ft=cpp et ts=4 sw=4:
