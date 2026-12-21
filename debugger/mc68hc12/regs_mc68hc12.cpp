#include "regs_mc68hc12.h"
#include "debugger.h"
#include "inst_mc68hc12.h"
#include "mc68hc12_init.h"
#include "pins_mc68hc12.h"
#include "seq_mc68hc12.h"

namespace debugger {
namespace mc68hc12 {

namespace {
//       0123456789012345678901234567890123456789012345678901234567
constexpr char line[] =
        "PC=xxxx SP=xxxx X=xxxx Y=xxxx A=xx B=xx CC=SXHINZVC U IPL=x";
// Where the HCS12X's CCRH, U and IPL, starts in |line|.
constexpr auto CCRH_POS = 51;
// Where internal_read() stores what it read: outside, captured.
constexpr uint16_t SCRATCH = 0xFFA0;
}  // namespace

RegsMc68hc12::RegsMc68hc12(PinsMc68hc12 *pins, Mc68hc12Init &init)
    : _pins(pins), _init(init), _wide(init.wideCcr()), _buffer(line) {
    if (!_wide)
        _buffer[CCRH_POS] = 0;
}

const char *RegsMc68hc12::cpu() const {
    return _init.cpuType();
}

void RegsMc68hc12::print() const {
    _buffer.hex16(3, _pc);
    _buffer.hex16(11, _sp);
    _buffer.hex16(18, _x);
    _buffer.hex16(25, _y);
    _buffer.hex8(32, _a);
    _buffer.hex8(37, _b);
    _buffer.bits(43, _cc, 0x80, line + 43);
    if (_wide) {
        _buffer.bits(CCRH_POS + 1, _cc >> 8, 0x80, "U");
        _buffer[CCRH_POS + 7] = '0' + ((_cc >> 8) & 7);
    }
    cli.println(_buffer);
}

void RegsMc68hc12::reset() {
    // SP is undefined after reset; put it in external RAM.
    constexpr uint16_t sp = 0x2000;
    static constexpr auto LDS = SeqMc68hc12().lds(sp).braPark();
    _pins->execInst(LDS.data(), LDS.size());
}

void RegsMc68hc12::save() {
    // SWI stacks the context; its vector points back to the park.
    static constexpr auto SWI = SeqMc68hc12().swi();
    const auto park = _pins->park();
    const uint8_t vec[] = {hi(park), lo(park)};
    const PinsMc68hc12::Window win{InstMc68hc12::VEC_SWI, vec, sizeof(vec)};
    PinsMc68hc12::Capture cap;
    _pins->execInst(SWI.data(), SWI.size(), &cap, frame(),
            PinsMc68hc12::EXIT_PARK, &win);
    uint8_t buf[MAX_FRAME];
    const auto sp = cap.frame(buf, frame());
    capture(sp, buf, true);
}

void RegsMc68hc12::capture(uint16_t sp, const uint8_t *frame, bool breakTrap) {
    _sp = sp + this->frame();
    if (_wide) {
        _cc = be16(frame);
        ++frame;
    } else {
        _cc = frame[0];
    }
    _b = frame[1];
    _a = frame[2];
    _x = be16(frame + 3);
    _y = be16(frame + 5);
    _pc = be16(frame + 7);
    if (breakTrap)
        --_pc;  // the SWI's address
}

void RegsMc68hc12::vectored(uint16_t pc) {
    _sp -= frame();
    _cc |= 0x10;  // I, as an interrupt sets it
    _pc = pc;
}

void RegsMc68hc12::restore() {
    _cc &= ~0x40;  // clear X bit to enable #XIRQ for step/suspend
    // The CPU builds the frame itself, so that a stack in internal RAM
    // works, and RTI takes it; an external one is answered from |frame|.
    auto PUSH_RTI = SeqMc68hc12()
                            .lds(_sp)
                            .ldd(_pc)
                            .pshd()
                            .ldd(_y)
                            .pshd()
                            .ldd(_x)
                            .pshd()
                            .ldaa(_a)
                            .psha()
                            .ldaa(_b)
                            .psha();
    if (_wide) {
        // The HCS12X's RTI pulls the whole CCR, CCRH first.
        PUSH_RTI.ldd(_cc).pshd();
    } else {
        PUSH_RTI.ldaa(lo(_cc)).psha();
    }
    PUSH_RTI.rti();
    // clang-format off
    const uint8_t frame[] = {
        hi(_cc), lo(_cc), _b, _a,
        hi(_x), lo(_x), hi(_y), lo(_y), hi(_pc), lo(_pc),
    };
    // clang-format on
    const auto size = this->frame();
    const PinsMc68hc12::Window win{
            static_cast<uint16_t>(_sp - size), frame + (_wide ? 0 : 1), size};
    PinsMc68hc12::Capture cap;
    _pins->execInst(PUSH_RTI.data(), PUSH_RTI.size(), &cap, size, _pc, &win);
}

uint8_t RegsMc68hc12::internal_read(uint16_t addr) const {
    const auto LDAA_STAA =
            SeqMc68hc12().ldaaExt(addr).staaExt(SCRATCH).braPark();
    PinsMc68hc12::Capture cap;
    _pins->execInst(LDAA_STAA.data(), LDAA_STAA.size(), &cap, 1);
    return cap.n ? cap.data[0] : 0;
}

void RegsMc68hc12::internal_write(uint16_t addr, uint8_t data) const {
    const auto LDAA_STAA = SeqMc68hc12().ldaa(data).staaExt(addr).braPark();
    PinsMc68hc12::Capture cap;
    _pins->execInst(LDAA_STAA.data(), LDAA_STAA.size(), &cap, 1);
}

void RegsMc68hc12::helpRegisters() const {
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

const Regs::RegList *RegsMc68hc12::listRegisters(uint_fast8_t n) const {
    static constexpr RegList REG_LIST[] = {
            {REGS8, 3, 1, UINT8_MAX},
            {REGS16, 5, 4, UINT16_MAX},
    };
    // The HCS12X's CC takes 16 bits.
    static constexpr RegList WIDE_LIST[] = {
            {REGS8, 2, 1, UINT8_MAX},
            {REGS8 + 2, 1, 3, UINT16_MAX},
            {REGS16, 5, 4, UINT16_MAX},
    };
    if (_wide)
        return n < 3 ? &WIDE_LIST[n] : nullptr;
    return n < 2 ? &REG_LIST[n] : nullptr;
}

bool RegsMc68hc12::setRegister(uint_fast8_t reg, uint32_t value) {
    switch (reg) {
    case 1:
        _a = value;
        break;
    case 2:
        _b = value;
        break;
    case 3:
        _cc = value;
        break;
    case 4:
        _pc = value;
        return true;
    case 5:
        _sp = value;
        break;
    case 6:
        _x = value;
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

}  // namespace mc68hc12
}  // namespace debugger

// Local Variables:
// mode: c++
// c-basic-offset: 4
// tab-width: 4
// End:
// vim: set ft=cpp et ts=4 sw=4:
