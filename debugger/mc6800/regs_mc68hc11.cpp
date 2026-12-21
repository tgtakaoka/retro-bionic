#include "regs_mc68hc11.h"
#include "debugger.h"
#include "mc68hc11_init.h"
#include "pins_mc68hc11.h"
#include "seq_mc6800.h"

namespace debugger {
namespace mc68hc11 {

using mc6800::SeqMc6800;

namespace {
// clang-format off
//                   012345678901234567890123456789012345678901234567890
const char line[] = "PC=xxxx SP=xxxx X=xxxx Y=xxxx A=xx B=xx CC=SXHINZVC";
// clang-format on
}  // namespace

RegsMc68hc11::RegsMc68hc11(mc6800::PinsMc6800Base *pins, Mc68hc11Init &init)
    : RegsMc6800(pins), _init(init) {
    _buffer.set(line);
}

const char *RegsMc68hc11::cpu() const {
    return "68HC11";
}

SoftwareType RegsMc68hc11::checkSoftwareType() {
    return _type = SW_MC68HC11;
}

void RegsMc68hc11::print() const {
    _buffer.hex16(3, _pc);
    _buffer.hex16(11, _sp);
    _buffer.hex16(18, _x);
    _buffer.hex16(25, _y);
    _buffer.hex8(32, _a);
    _buffer.hex8(37, _b);
    _buffer.bits(43, _cc, 0x80, line + 43);
    cli.println(_buffer);
}

void RegsMc68hc11::save() {
    static const uint8_t SWI = 0x3F;  // 1:N:w:W:W:W:W:W:W:W:W:n:V:v
    _pins->injectReads(&SWI, sizeof(SWI));
    uint8_t context[9];
    _pins->captureWrites(context, sizeof(context), &_sp);
    // SWI pushes low bytes first: PCL, PCH, YL, YH, XL, XH, A, B, CC.
    _pc = le16(context) - 1;  // back over the injected SWI
    _y = le16(context + 2);
    _x = le16(context + 4);
    _a = context[6];
    _b = context[7];
    _cc = context[8];
    // Answer the SWI vector fetch with the saved PC.
    context[0] = 0;  // irrelevant data
    context[1] = hi(_pc);
    context[2] = lo(_pc);
    _pins->injectReads(context, 3);
}

void RegsMc68hc11::restore() {
    _cc &= ~0x40;  // clear X bit to enable #XIRQ for step/suspend
    const uint16_t sp = _sp - 9;  // RTI pulls 9 bytes back to _sp
    const auto LDS_RTI = SeqMc6800()
                                 .lds(sp)
                                 .rti()
                                 .pull(_cc)
                                 .pull(_b)
                                 .pull(_a)
                                 .pull16(_x)
                                 .pull16(_y)
                                 .pull16(_pc);
    _pins->injectReads(LDS_RTI.data(), LDS_RTI.size());
}

uint16_t RegsMc68hc11::capture(const mc6800::Signals *stack, bool step) {
    _sp = stack->addr;
    _pc = uint16(stack->next(1)->data, stack->data);
    if (!step)
        --_pc;
    _y = uint16(stack->next(3)->data, stack->next(2)->data);
    _x = uint16(stack->next(5)->data, stack->next(4)->data);
    _a = stack->next(6)->data;
    _b = stack->next(7)->data;
    _cc = stack->next(8)->data;
    return _pc;
}

void RegsMc68hc11::helpRegisters() const {
    cli.println("?Reg: PC SP X Y A B D CC");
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
        "Y",   // 7
        "D",   // 8
};

const Regs::RegList *RegsMc68hc11::listRegisters(uint_fast8_t n) const {
    static constexpr RegList REG_LIST[] = {
            {REGS8, 3, 1, UINT8_MAX},
            {REGS16, 5, 4, UINT16_MAX},
    };
    return n < 2 ? &REG_LIST[n] : nullptr;
}

bool RegsMc68hc11::setRegister(uint_fast8_t reg, uint32_t value) {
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
    case 7:
        _y = value;
        break;
    case 8:
        _d(value);
        break;
    }
    return false;
}

uint8_t RegsMc68hc11::internal_read(uint16_t addr) const {
    const auto LDAA = SeqMc6800().ldaa(addr);
    _pins->injectReads(LDAA.data(), LDAA.size(), 4);
    const auto STAA =
            SeqMc6800().staa(_init.is_internal(0x8000) ? 0xFF00 : 0x8000);
    _pins->injectReads(STAA.data(), STAA.size());
    uint8_t data;
    _pins->captureWrites(&data, sizeof(data));
    return data;
}

void RegsMc68hc11::internal_write(uint16_t addr, uint8_t data) const {
    const auto LDAA_STAA = SeqMc6800().ldaaImm(data).staa(addr);
    _pins->injectReads(LDAA_STAA.data(), LDAA_STAA.size(), 6);
}

}  // namespace mc68hc11
}  // namespace debugger

// Local Variables:
// mode: c++
// c-basic-offset: 4
// tab-width: 4
// End:
// vim: set ft=cpp et ts=4 sw=4:
