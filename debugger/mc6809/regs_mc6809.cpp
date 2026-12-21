#include "regs_mc6809.h"
#include "debugger.h"
#include "pins_mc6809_base.h"
#include "seq_mc6809.h"
#include "signals_mc6809.h"

namespace debugger {
namespace mc6809 {
namespace {
const char line1[] =
        // 2345678901234567890123456789012345678901234567890123456789012
        "PC=xxxx S=xxxx X=xxxx Y=xxxx U=xxxx A=xx B=xx DP=xx CC=EFHINZVC";
const char line2[] =
        // 234567890123456789012345678901234567890123456789
        "               D=xxxx W=xxxx V=xxxx E=xx F=xx MD=x";
}  // namespace

RegsMc6809::RegsMc6809(PinsMc6809Base *pins)
    : _pins(pins), _buffer1(line1), _buffer2(line2) {}

/**
 * How to determine MC6809 variants.
 *
 * MC6809/HD6309
 *   CLRB
 *   FDB $1043
 *       ; NOP  on MC6809 ; 1:x:x
 *       ; COMD on HD6309 ; 1:2:N
 *   B=$00: MC6809
 *   B=$FF: HD6309
 */

SoftwareType RegsMc6809::checkSoftwareType() {
    static constexpr auto DETECT_6309 =
            SeqMc6809().clrb(0x10).comd(0xF7).stb(0x8000);
    _pins->injectReads(DETECT_6309.data(), DETECT_6309.size());
    uint8_t b;
    _pins->captureWrites(&b, sizeof(b));
    _type = (b == 0) ? SW_MC6809 : SW_HD6309;
    return _type;
}

const char *RegsMc6809::cpu() const {
    return _type == SW_MC6809 ? "MC6809" : "HD6309";
}

void RegsMc6809::print() const {
    _buffer1.hex16(3, _pc);
    _buffer1.hex16(10, _s);
    _buffer1.hex16(17, _x);
    _buffer1.hex16(24, _y);
    _buffer1.hex16(31, _u);
    _buffer1.hex8(38, _a);
    _buffer1.hex8(43, _b);
    _buffer1.hex8(49, _dp);
    _buffer1.bits(55, _cc, 0x80, line1 + 55);
    cli.println(_buffer1);
    _pins->idle();
    if (_type == SW_MC6809)
        return;

    _buffer2.hex16(17, _d());
    _buffer2.hex16(24, _w());
    _buffer2.hex16(31, _v);
    _buffer2.hex8(38, _e);
    _buffer2.hex8(43, _f);
    _buffer2.hex1(49, _md);
    cli.println(_buffer2);
    _pins->idle();
}

void RegsMc6809::reset() {
    loadStack(0x8000);  // pre-decrement stack
}

void RegsMc6809::save() {
    uint8_t context[14];
    uint16_t sp;
    const auto n = _pins->captureContext(context, sp);
    saveContext(context, n, sp + 1);
    _pc -= 1;  //  offset SWI instruction.
}

void RegsMc6809::restore() {
    if (_type == SW_HD6309) {
        loadMode(_md);
        loadVW();
    }
    loadStack(_s - (_md ? 14 : 12));
    // RTI pulls the whole frame only when the CC it pulls has E set.
    auto RTI = SeqMc6809().rti().pull(_cc | 0x80).pull(_a).pull(_b);
    if (_md)
        RTI.pull(_e).pull(_f);
    RTI.pull(_dp).pull16(_x).pull16(_y).pull16(_u);
    // With E clear, RTI returns two bytes early, to an injected ANDCC that
    // takes E back out of the CC the program runs with.
    const auto clearE = (_cc & 0x80) == 0;
    RTI.pull16(clearE ? _pc - 2 : _pc);
    _pins->injectReads(RTI.data(), RTI.size(), RTI.size() + 1);
    if (clearE) {
        static constexpr auto ANDCC = SeqMc6809().andcc(0x7F);
        _pins->injectReads(ANDCC.data(), ANDCC.size(), 3);
    }
}

uint8_t RegsMc6809::contextLength() const {
    return _md ? 14 : 12;
}

uint16_t RegsMc6809::capture(const Signals *frame, bool step) {
    const auto sp = frame->addr;
    uint8_t context[14];
    uint8_t cap = 0;
    for (auto s = frame; s->write(); s = s->next())
        context[cap++] = s->data;
    saveContext(context, cap, sp + 1U);
    if (!step)
        _pc -= 1;  // offset SWI
    return _pc;
}

void RegsMc6809::saveContext(uint8_t *context, uint8_t n, uint16_t sp) {
    _s = sp;
    _md = (n == 14);  // a native-mode HD6309 also pushes E and F
    // Capturing writes to stack in little endian order.
    _pc = le16(context + 0);
    _u = le16(context + 2);
    _y = le16(context + 4);
    _x = le16(context + 6);
    _dp = context[8];
    uint8_t i = 8;
    if (_md) {
        _f = context[++i];
        _e = context[++i];
    }
    _b = context[++i];
    _a = context[++i];
    _cc = context[++i];
    if (_type == SW_HD6309)
        saveVW();
}

void RegsMc6809::loadStack(uint16_t sp) const {
    const auto LDS = SeqMc6809().lds(sp);
    _pins->injectReads(LDS.data(), LDS.size());
}

void RegsMc6809::loadMode(bool native) const {
    const auto LDMD = SeqMc6809().ldmd(native ? 1 : 0);
    _pins->injectReads(LDMD.data(), LDMD.size(), 5);
}

uint16_t RegsMc6809::saveW() const {
    static constexpr auto STW = SeqMc6809().stw(0x8000);
    _pins->injectReads(STW.data(), STW.size());
    uint8_t buffer[2];
    _pins->captureWrites(buffer, sizeof(buffer));
    return be16(buffer);
}

void RegsMc6809::saveVW() {
    _w(saveW());
    static constexpr auto TFR = SeqMc6809().tfrVW();
    _pins->injectReads(TFR.data(), TFR.size(), _md ? 4 : 6);
    _v = saveW();
}

void RegsMc6809::loadW(uint16_t val) const {
    const auto LDW = SeqMc6809().ldw(val);
    _pins->injectReads(LDW.data(), LDW.size());
}

void RegsMc6809::loadVW() const {
    loadW(_v);
    static constexpr auto TFR = SeqMc6809().tfrWV();
    _pins->injectReads(TFR.data(), TFR.size(), _md ? 4 : 6);
    loadW(_w());
}

void RegsMc6809::helpRegisters() const {
    cli.print("?Reg: PC S U Y X A B D");
    if (_type == SW_HD6309)
        cli.print(" E F W Q V");
    cli.println(" CC DP");
}

constexpr const char *REGS8[] = {
        "A",   // 1
        "B",   // 2
        "CC",  // 3
        "DP",  // 4
};
constexpr const char *REGS16[] = {
        "PC",  // 5
        "SP",  // 6
        "S",   // 7
        "U",   // 8
        "X",   // 9
        "Y",   // 10
        "D",   // 11
};
constexpr const char *REGS8_6309[] = {
        "E",  // 12
        "F",  // 13
};
constexpr const char *REGS16_6309[] = {
        "W",  // 14
        "V",  // 15
};
constexpr const char *REGS32_6309[] = {
        "Q",  // 16
};
constexpr const char *REGS1_6309[] = {
        "MD",  // 17
};

const Regs::RegList *RegsMc6809::listRegisters(uint_fast8_t n) const {
    static constexpr RegList REG_LIST[] = {
            {REGS8, 4, 1, UINT8_MAX},
            {REGS16, 7, 5, UINT16_MAX},
            {REGS8_6309, 2, 12, UINT8_MAX},
            {REGS16_6309, 2, 14, UINT16_MAX},
            {REGS32_6309, 1, 16, UINT32_MAX},
            {REGS1_6309, 1, 17, 1},
    };
    const uint_fast8_t r = (_type == SW_MC6809) ? 2 : 6;
    return n < r ? &REG_LIST[n] : nullptr;
}

bool RegsMc6809::setRegister(uint_fast8_t reg, uint32_t value) {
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
        _dp = value;
        break;
    case 5:
        _pc = value;
        return true;
    case 6:
    case 7:
        _s = value;
        break;
    case 8:
        _u = value;
        break;
    case 9:
        _x = value;
        break;
    case 10:
        _y = value;
        break;
    case 11:
        _d(value);
        break;
    case 12:
        _e = value;
        break;
    case 13:
        _f = value;
        break;
    case 14:
        _w(value);
        break;
    case 15:
        _v = value;
        break;
    case 16:
        _q(value);
        break;
    case 17:
        _md = value;
        break;
    }
    return false;
}

}  // namespace mc6809
}  // namespace debugger

// Local Variables:
// mode: c++
// c-basic-offset: 4
// tab-width: 4
// End:
// vim: set ft=cpp et ts=4 sw=4:
