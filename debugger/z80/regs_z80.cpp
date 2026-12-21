#include "regs_z80.h"
#include "debugger.h"
#include "mems_z80.h"
#include "seq_z80.h"

namespace debugger {
namespace z80 {
namespace {
// clang-format off
//                              1         2         3         4         5         6
//                    0123456789012345678901234567890123456789012345678901234567890
const char line1[] = "PC=xxxx SP=xxxx  BC=xxxx DE=xxxx HL=xxxx A=xx F=SZ1H1VNC I=xx";
const char line2[] = "IX=xxxx IY=xxxx (BC=xxxx DE=xxxx HL=xxxx A=xx F=SZ1H1VNC)";
// clang-format on
}  // namespace

RegsZ80::RegsZ80(PinsZ80Base *pins)
    : _pins(pins), _buffer1(line1), _buffer2(line2) {}

const char *RegsZ80::cpu() const {
    return "Z80";
}

void RegsZ80::print() const {
    auto main = _buffer1;
    main.hex16(3, _pc);
    main.hex16(11, _sp);
    main.hex16(20, _main.bc());
    main.hex16(28, _main.de());
    main.hex16(36, _main.hl());
    main.hex8(43, _main.a);
    main.bits(48, _main.f, 0x80, main + 48);
    main.hex8(59, _i);
    cli.println(main);
    _pins->idle();
    auto alt = _buffer2;
    alt.hex16(3, _ix);
    alt.hex16(11, _iy);
    alt.hex16(20, _alt.bc());
    alt.hex16(28, _alt.de());
    alt.hex16(36, _alt.hl());
    alt.hex8(43, _alt.a);
    alt.bits(48, _alt.f, 0x80, alt + 48);
    cli.println(alt);
    _pins->idle();
}

void RegsZ80::exchangeRegs() const {
    static constexpr auto EXCHANGE = SeqZ80().exAf().exx();
    _pins->execInst(EXCHANGE.data(), EXCHANGE.size());
}

void RegsZ80::saveRegs(reg &regs) const {
    static constexpr auto PUSH_ALL =
            SeqZ80().pushAf().pushBc().pushDe().pushHl();
    _pins->captureWrites(
            PUSH_ALL.data(), PUSH_ALL.size(), (uint8_t *)&regs, sizeof(regs));
}

void RegsZ80::restoreRegs(const reg &regs) const {
    const auto POP_ALL = SeqZ80().popAf(uint16(regs.a, regs.f))
                                 .popBc(regs.bc())
                                 .popDe(regs.de())
                                 .popHl(regs.hl());
    _pins->execInst(POP_ALL.data(), POP_ALL.size());
}

void RegsZ80::save() {
    // LD A,I copies IFF2, which a halt's NMI left as the program had it
    static constexpr auto SAVE_MAIN = SeqZ80().rst0()
                                              .pushAf()
                                              .ldAI()
                                              .pushAf()
                                              .di()
                                              .pushBc()
                                              .pushDe()
                                              .pushHl();
    uint8_t buffer[12];
    _sp = _pins->captureWrites(
            SAVE_MAIN.data(), SAVE_MAIN.size(), buffer, sizeof(buffer));
    _sp += 1;  // RST's first push is at SP-1
    _pc = be16(buffer) - 1;  // offset RST instruction
    _main.a = buffer[2];
    _main.f = buffer[3];
    _i = buffer[4];
    _iff = (buffer[5] & 0x04) != 0;  // P/V
    _main.b = buffer[6];
    _main.c = buffer[7];
    _main.d = buffer[8];
    _main.e = buffer[9];
    _main.h = buffer[10];
    _main.l = buffer[11];
    exchangeRegs();
    saveRegs(_alt);
    exchangeRegs();
    static constexpr auto SAVE_OTHERS = SeqZ80().pushIx().pushIy();
    _pins->captureWrites(SAVE_OTHERS.data(), SAVE_OTHERS.size(), buffer, 4);
    _ix = be16(buffer + 0);
    _iy = be16(buffer + 2);
}

void RegsZ80::restore() {
    const auto LD_OTHERS = SeqZ80().ldA(_i).ldIA().popIy(_iy).popIx(_ix);
    _pins->execInst(LD_OTHERS.data(), LD_OTHERS.size());
    restoreRegs(_main);
    exchangeRegs();
    restoreRegs(_alt);
    exchangeRegs();
    auto LD_ALL = SeqZ80().ldSp(_sp);
    if (_iff) {
        LD_ALL.ei();  // takes effect after JP
    } else {
        LD_ALL.di();
    }
    LD_ALL.jp(_pc);
    _pins->execInst(LD_ALL.data(), LD_ALL.size());
}

void RegsZ80::helpRegisters() const {
    cli.println("?Reg: PC SP IX IY BC DE HL A F B C D E H L I EX EXX");
}

constexpr const char *REGS8[] = {
        "F",  // 1
        "A",  // 2
        "B",  // 3
        "C",  // 4
        "D",  // 5
        "E",  // 6
        "H",  // 7
        "L",  // 8
        "I",  // 9
};
constexpr const char *REGS16[] = {
        "PC",  // 10
        "SP",  // 11
        "BC",  // 12
        "DE",  // 13
        "HL",  // 14
        "IX",  // 15
        "IY",  // 16
};
constexpr const char *EXCHANGE[] = {
        "EX",   // 17
        "EXX",  // 18
};

const Regs::RegList *RegsZ80::listRegisters(uint_fast8_t n) const {
    static constexpr RegList REG_LIST[] = {
            {REGS8, 9, 1, UINT8_MAX},
            {REGS16, 7, 10, UINT16_MAX},
            {EXCHANGE, 2, 17, 1},
    };
    return n < 3 ? &REG_LIST[n] : nullptr;
}

bool RegsZ80::setRegister(uint_fast8_t reg, uint32_t value) {
    switch (reg) {
    case 10:
        _pc = value;
        return true;
    case 11:
        _sp = value;
        break;
    case 12:
        _main.setbc(value);
        break;
    case 13:
        _main.setde(value);
        break;
    case 14:
        _main.sethl(value);
        break;
    case 15:
        _ix = value;
        break;
    case 16:
        _iy = value;
        break;
    case 1:
        _main.f = value;
        break;
    case 2:
        _main.a = value;
        break;
    case 3:
        _main.b = value;
        break;
    case 4:
        _main.c = value;
        break;
    case 5:
        _main.d = value;
        break;
    case 6:
        _main.e = value;
        break;
    case 7:
        _main.h = value;
        break;
    case 8:
        _main.l = value;
        break;
    case 9:
        _i = value;
        break;
    case 17:
        swap8(_main.a, _alt.a);
        swap8(_main.f, _alt.f);
        break;
    case 18:
        swap8(_main.b, _alt.b);
        swap8(_main.c, _alt.c);
        swap8(_main.d, _alt.d);
        swap8(_main.e, _alt.e);
        swap8(_main.h, _alt.h);
        swap8(_main.l, _alt.l);
        break;
    }
    return false;
}

}  // namespace z80
}  // namespace debugger

// Local Variables:
// mode: c++
// c-basic-offset: 4
// tab-width: 4
// End:
// vim: set ft=cpp et ts=4 sw=4:
