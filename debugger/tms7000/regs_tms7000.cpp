#include "regs_tms7000.h"
#include "debugger.h"
#include "pins_tms7000.h"
#include "seq_tms7000.h"

namespace debugger {
namespace tms7000 {

namespace {
// Indexed by hardwareType() + clockType()
const char *const CPU_NAMES[/*HardwareType*/] = {
        "TMS7000",     // 0+0
        "TMS7000NL4",  // 0+1
        "TMS70C00",    // 0+2
        "TMS7001",     // 3+0
        "TMS7001NL4",  // 3+1
        "",            // no TMS70C01
        "TMS7002",     // 6+0
        "",            // no TMS7002NL4
        "TMS70C02",    // 6+2
};

//                   01234567890123456789012345678901234
const char line[] = "PC=xxxx SP=xx A=xx B=xx ST=CNZ#####";
}  // namespace

RegsTms7000::RegsTms7000(PinsTms7000 *pins) : _pins(pins), _buffer(line) {}

const char *RegsTms7000::cpu() const {
    return CPU_NAMES[HW_TMS7000];
}

const char *RegsTms7000::cpuName() const {
    const auto type = _pins->hardwareType() + _pins->clockType();
    return CPU_NAMES[type];
}

void RegsTms7000::print() const {
    _buffer.hex16(3, _pc);
    _buffer.hex8(11, _sp);
    _buffer.hex8(16, _a);
    _buffer.hex8(21, _b);
    _buffer.bits(27, _st, 0x80, line + 27);
    cli.println(_buffer);
    _pins->idle();
}

void RegsTms7000::save() {
    // An interrupt taken before PUSH ST would feed it to its vector reads
    _pins->park();
    // Writes to @>8000 are captured
    static constexpr auto SAVE_ALL = SeqTms7000()
                                             .pushSt()
                                             .dint()  // RETI restores it
                                             .sta(0x8000)
                                             .popA()
                                             .sta(0x8000)
                                             .movBA()
                                             .sta(0x8000)
                                             .stsp()
                                             .movBA()
                                             .sta(0x8000);
    uint8_t buffer[4];
    _pc = _pins->captureWrites(
            SAVE_ALL.data(), SAVE_ALL.size(), buffer, sizeof(buffer));
    write_internal(A, buffer[0]);
    _st = buffer[1];
    write_internal(B, buffer[2]);
    _sp = buffer[3];
}

void RegsTms7000::restore() {
    // RETI loads PC and ST at once, so an interrupt it enables pushes _pc
    const auto LOAD_ALL = SeqTms7000()
                                  .dint()
                                  .movImmB(_sp)
                                  .ldsp()
                                  .movImmA(_st)
                                  .pushA()
                                  .movImmA(hi(_pc))
                                  .pushA()
                                  .movImmA(lo(_pc))
                                  .pushA()
                                  .movImmB(_b)
                                  .movImmA(_a)
                                  .reti();
    _pins->execInst(LOAD_ALL.data(), LOAD_ALL.size());
}

void RegsTms7000::restoreA() {
    write_internal(A, _a);
}

uint8_t RegsTms7000::read_internal(uint16_t addr) {
    const auto READ = SeqTms7000().lda(addr);
    _pins->execInst(READ.data(), READ.size(), 1);
    static constexpr auto CAPTURE = SeqTms7000().sta(0x8000);
    uint8_t data;
    _pins->captureWrites(CAPTURE.data(), CAPTURE.size(), &data, sizeof(data));
    restoreA();
    return data;
}

void RegsTms7000::write_internal(uint16_t addr, uint8_t data) {
    // A and B also update the saved copies restore() loads
    if (addr == A) {
        _a = data;
        const auto MOV_A = SeqTms7000().movImmA(_a);
        _pins->execInst(MOV_A.data(), MOV_A.size());
        return;
    }
    if (addr == B) {
        _b = data;
        const auto MOV_B = SeqTms7000().movImmB(_b);
        _pins->execInst(MOV_B.data(), MOV_B.size());
        return;
    }
    const auto WRITE = SeqTms7000().movImmA(data).sta(addr);
    _pins->execInst(WRITE.data(), WRITE.size(), 1);
    restoreA();
}

void RegsTms7000::helpRegisters() const {
    cli.println("?Reg: PC SP A B ST");
}

constexpr const char *REGS8[] = {
        "ST",  // 1
        "A",   // 2
        "B",   // 3
        "SP",  // 4
};
constexpr const char *REGS16[] = {
        "PC",  // 5
};

const Regs::RegList *RegsTms7000::listRegisters(uint_fast8_t n) const {
    static constexpr RegList REG_LIST[] = {
            {REGS8, 4, 1, UINT8_MAX},
            {REGS16, 1, 5, UINT16_MAX},
    };
    return n < 2 ? &REG_LIST[n] : nullptr;
}

bool RegsTms7000::setRegister(uint_fast8_t reg, uint32_t value) {
    switch (reg) {
    case 5:
        _pc = value;
        return true;
    case 4:
        _sp = value;
        break;
    case 2:
        write_internal(A, value);
        break;
    case 3:
        write_internal(B, value);
        break;
    case 1:
        _st = value;
        break;
    }
    return false;
}

}  // namespace tms7000
}  // namespace debugger

// Local Variables:
// mode: c++
// c-basic-offset: 4
// tab-width: 4
// End:
// vim: set ft=cpp et ts=4 sw=4:
