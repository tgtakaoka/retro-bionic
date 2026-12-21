#include "regs_mc6800.h"
#include "debugger.h"
#include "mems_mc6800.h"
#include "pins_mc6800_base.h"
#include "seq_mc6800.h"

namespace debugger {
namespace mc6800 {
namespace {
const char *const CPU[] = {
        "MC6800",    // SW_MC6800
        "MB8861",    // SW_MB8861
        "MC6801",    // SW_MC6801
        "HD6301",    // SW_HD6301
        "MC68HC11",  // SW_MC68HC11
};

//                   012345678901234567890123456789012345678901
const char line[] = "PC=xxxx SP=xxxx X=xxxx A=xx B=xx CC=HINZVC";
}  // namespace

RegsMc6800::RegsMc6800(PinsMc6800Base *pins) : _pins(pins), _buffer(line) {}

/**
 * MC6800 or MB8861 (MB8870): $EC $01 is CPX 1,X on the MC6800 and ADX #1
 * on the MB8861, so the stored X is $FFFF on the MC6800, $0000 on the
 * MB8861.
 */

SoftwareType RegsMc6800::checkSoftwareType() {
    // CPX reads all four bytes of the NOPs, ADX the first two.
    static constexpr auto DETECT_8861 =
            SeqMc6800().ldx(0xFFFF).cpxX(1).nop().nop().stx(0x0100);
    _pins->injectReads(DETECT_8861.data(), DETECT_8861.size());
    uint8_t x[2];
    _pins->captureWrites(x, sizeof(x));
    _type = x[0] ? SW_MC6800 : SW_MB8861;
    return _type;
}

const char *RegsMc6800::cpu() const {
    return CPU[_type];
}

const char *RegsMc6800::cpuName() const {
    return cpu();
}

void RegsMc6800::print() const {
    _buffer.hex16(3, _pc);
    _buffer.hex16(11, _sp);
    _buffer.hex16(18, _x);
    _buffer.hex8(25, _a);
    _buffer.hex8(30, _b);
    _buffer.bits(36, _cc, 0x20, line + 36);
    _pins->idle();
    cli.println(_buffer);
}

void RegsMc6800::reset() {
    static constexpr auto LDS_7FFF = SeqMc6800().lds(0x7FFF);
    _pins->injectReads(LDS_7FFF.data(), LDS_7FFF.size());
}

void RegsMc6800::save() {
    const uint8_t SWI = 0x3F;  // 1:N:w:W:W:W:W:W:W:n:V:v
                               // 1:N:x:w:W:W:W:W:W:W:V:v (HD6301)
    _pins->injectReads(&SWI, sizeof(SWI));
    uint8_t context[7];
    _pins->captureWrites(context, sizeof(context), &_sp);
    // SWI pushes low bytes first: PCL, PCH, XL, XH, A, B, CC.
    _pc = le16(context) - 1;  // back over the injected SWI
    _x = le16(context + 2);
    _a = context[4];
    _b = context[5];
    _cc = context[6];
    // Answer the SWI vector fetch with the saved PC.
    const auto readVector = _pins->nonVmaAfterContextSave() ? 3 : 2;
    context[0] = 0;  // irrelevant data
    context[readVector - 2] = hi(_pc);
    context[readVector - 1] = lo(_pc);
    _pins->injectReads(context, readVector);
}

void RegsMc6800::restore() {
    const uint16_t sp = _sp - 7;  // RTI pulls 7 bytes back to _sp
    const auto LDS_RTI = SeqMc6800()
                                 .lds(sp)
                                 .rti()
                                 .pull(_cc)
                                 .pull(_b)
                                 .pull(_a)
                                 .pull16(_x)
                                 .pull16(_pc);
    _pins->injectReads(LDS_RTI.data(), LDS_RTI.size());
}

uint16_t RegsMc6800::capture(const Signals *stack, bool step) {
    _sp = stack->addr;
    _pc = uint16(stack->next(1)->data, stack->data);
    if (!step)
        --_pc;
    _x = uint16(stack->next(3)->data, stack->next(2)->data);
    _a = stack->next(4)->data;
    _b = stack->next(5)->data;
    _cc = stack->next(6)->data;
    return _pc;
}

void RegsMc6800::helpRegisters() const {
    cli.println("?Reg: PC SP X A B CC");
}

constexpr const char *REGS8[] = {
        "A",   // 1
        "B",   // 2
        "CC",  // 3
};
constexpr const char *REGS16[] = {
        "PC",  // 4
        "SP",  // 5
        "X",   // 6
};

const Regs::RegList *RegsMc6800::listRegisters(uint_fast8_t n) const {
    static constexpr RegList REG_LIST[] = {
            {REGS8, 3, 1, UINT8_MAX},
            {REGS16, 3, 4, UINT16_MAX},
    };
    return n < 2 ? &REG_LIST[n] : nullptr;
}

bool RegsMc6800::setRegister(uint_fast8_t reg, uint32_t value) {
    switch (reg) {
    case 4:
        _pc = value;
        return true;
    case 5:
        _sp = value;
        break;
    case 6:
        _x = value;
        break;
    case 1:
        _a = value;
        break;
    case 2:
        _b = value;
        break;
    case 3:
        _cc = value;
        break;
    }
    return false;
}

}  // namespace mc6800
}  // namespace debugger

// Local Variables:
// mode: c++
// c-basic-offset: 4
// tab-width: 4
// End:
// vim: set ft=cpp et ts=4 sw=4:
