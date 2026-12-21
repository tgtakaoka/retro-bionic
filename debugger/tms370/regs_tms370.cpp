#include "regs_tms370.h"
#include "debugger.h"
#include "pins_tms370.h"
#include "seq_tms370.h"

namespace debugger {
namespace tms370 {

namespace {
//                   01234567890123456789012345678901234
const char line[] = "PC=xxxx SP=xx A=xx B=xx ST=CNZV11__";
}  // namespace

RegsTms370::RegsTms370(PinsTms370 *pins) : _pins(pins), _buffer(line) {}

const char *RegsTms370::cpu() const {
    return "TMS370";
}

void RegsTms370::print() const {
    _buffer.hex16(3, _pc);
    _buffer.hex8(11, _sp);
    _buffer.hex8(16, _a);
    _buffer.hex8(21, _b);
    _buffer.bits(27, _st, 0x80, line + 27);
    cli.println(_buffer);
    _pins->idle();
}

/* CAVEAT: Disabling AUTO_WAIT makes interrupt response stall; the
   cause is unknown. */
void RegsTms370::reset() {
    // with DISABLE_AUTO_WAIT, set SCCR1.4 (AUTO-WAIT DISABLE)
    constexpr auto DUMMY = 0x2000;
    static constexpr uint8_t CONFIG[] = {
        lo(DUMMY), hi(DUMMY),  // inject dummy reset vector
#if DISABLE_AUTO_WAIT
        0xF7, 0x10, 0x11,      // MOV #AUTO_WAIT_DISABLE, SCCR1
#endif
    };
    _pins->injectReads(CONFIG, sizeof(CONFIG));
}

// Writes to 8000H are captured.
void RegsTms370::save() {
    static constexpr auto SAVE_ALL = SeqTms370()
                                             .pushSt(SeqTms370::LDST)
                                             .ldst(0)  // DINT; RTI restores ST
                                             .movATo(0x8000)
                                             .popA(SeqTms370::MOV_A_MEM)
                                             .movATo(0x8000)
                                             .movBA(SeqTms370::MOV_A_MEM)
                                             .movATo(0x8000)
                                             .stsp(SeqTms370::MOV_B_A)
                                             .movBA(SeqTms370::MOV_A_MEM)
                                             .movATo(0x8000);
    uint8_t buffer[4];
    _pc = _pins->captureWrites(
            SAVE_ALL.data(), SAVE_ALL.size(), buffer, sizeof(buffer));
    _a = buffer[0];
    _st = buffer[1];
    _b = buffer[2];
    _sp = buffer[3];
    // STSP left SP in A and B
    write_internal(A, _a);
    write_internal(B, _b);
}

void RegsTms370::restore() {
    // RTI loads PC and ST at once, so an interrupt it enables pushes _pc.
    const auto LOAD_ALL = SeqTms370()
                                  .movImmB(_sp)
                                  .ldsp(SeqTms370::MOV_IMM_A)
                                  .movImmA(_st)
                                  .pushA(SeqTms370::MOV_IMM_A)
                                  .movImmA(hi(_pc))
                                  .pushA(SeqTms370::MOV_IMM_A)
                                  .movImmA(lo(_pc))
                                  .pushA(SeqTms370::MOV_IMM_B)
                                  .movImmB(_b)
                                  .movImmA(_a)
                                  .rti();
    _pins->injectReads(LOAD_ALL.data(), LOAD_ALL.size());
}

// A is the scratch register; each sequence reloads it from _a.
uint_fast8_t RegsTms370::read_internal(uint16_t addr) {
    const auto CAPTURE = SeqTms370().movAFrom(addr).movATo(0x8000).movImmA(_a);
    uint8_t data;
    _pins->captureWrites(CAPTURE.data(), CAPTURE.size(), &data, sizeof(data));
    return data;
}

void RegsTms370::write_internal(uint16_t addr, uint8_t data) {
    // A and B also update the saved copies restore() loads
    if (addr == A) {
        _a = data;
        const auto MOV_A = SeqTms370().movImmA(_a);
        _pins->injectReads(MOV_A.data(), MOV_A.size());
        return;
    }
    if (addr == B) {
        _b = data;
        const auto MOV_B = SeqTms370().movImmB(_b);
        _pins->injectReads(MOV_B.data(), MOV_B.size());
        return;
    }
    const auto WRITE = SeqTms370().movImmA(data).movATo(addr).movImmA(_a);
    _pins->injectReads(WRITE.data(), WRITE.size());
}

uint_fast8_t RegsTms370::read_peripheral(uint8_t addr) {
    const auto CAPTURE = SeqTms370().movAFromP(addr).movATo(0x8000).movImmA(_a);
    uint8_t data;
    _pins->captureWrites(CAPTURE.data(), CAPTURE.size(), &data, sizeof(data));
    return data;
}

void RegsTms370::write_peripheral(uint8_t addr, uint8_t data) {
    const auto WRITE = SeqTms370().movImmP(data, addr);
    _pins->injectReads(WRITE.data(), WRITE.size());
}

void RegsTms370::helpRegisters() const {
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

const Regs::RegList *RegsTms370::listRegisters(uint_fast8_t n) const {
    static constexpr RegList REG_LIST[] = {
            {REGS8, 4, 1, UINT8_MAX},
            {REGS16, 1, 5, UINT16_MAX},
    };
    return n < 2 ? &REG_LIST[n] : nullptr;
}

bool RegsTms370::setRegister(uint_fast8_t reg, uint32_t value) {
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

}  // namespace tms370
}  // namespace debugger

// Local Variables:
// mode: c++
// c-basic-offset: 4
// tab-width: 4
// End:
// vim: set ft=cpp et ts=4 sw=4:
