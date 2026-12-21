#include "regs_tlcs90.h"
#include "debugger.h"
#include "pins_tlcs90.h"
#include "seq_tlcs90.h"

namespace debugger {
namespace tlcs90 {
namespace {
// clang-format off
//                              1         2         3         4         5
//                    01234567890123456789012345678901234567890123456789012345
const char line1[] = "PC=xxxx SP=xxxx  BC=xxxx DE=xxxx HL=xxxx A=xx F=SZIHXVNC";
const char line2[] = "IX=xxxx IY=xxxx (BC=xxxx DE=xxxx HL=xxxx A=xx F=SZIHXVNC)";
// clang-format on

// Interrupt enable flag in F, shared with F'
constexpr uint8_t IFF = 0x20;
}  // namespace

RegsTlcs90::RegsTlcs90(PinsTlcs90 *pins)
    : _pins(pins), _buffer1(line1), _buffer2(line2) {}

const char *RegsTlcs90::cpu() const {
    return "TLCS90";
}

void RegsTlcs90::print() const {
    auto &main = _buffer1;
    main.hex16(3, _pc);
    main.hex16(11, _sp);
    main.hex16(20, _main.bc());
    main.hex16(28, _main.de());
    main.hex16(36, _main.hl());
    main.hex8(43, _main.a);
    main.bits(48, _main.f, 0x80, main + 48);
    cli.println(main);
    auto &alt = _buffer2;
    alt.hex16(3, _ix);
    alt.hex16(11, _iy);
    alt.hex16(20, _alt.bc());
    alt.hex16(28, _alt.de());
    alt.hex16(36, _alt.hl());
    alt.hex8(43, _alt.a);
    alt.bits(48, _alt.f, 0x80, alt + 48);
    cli.println(alt);
}

void RegsTlcs90::reset() {
    static constexpr auto CONFIG =
            SeqTlcs90()
                    .ldIo(0xC7, 0x40)  // P3CR: normal wait
                    // Disable watchdog timer
                    .ldIo(0xD2, 0x00)  // WDMOD: ~WDTE
                    .ldIo(0xD3, 0xB1)  // WDCR
                    .ldSp(0x1000)
                    .jp(0x0000);
    _pins->execInst(CONFIG.data(), CONFIG.size());
}

bool RegsTlcs90::saveContext(const Signals *frame) {
    // An interrupt pushes PCH, PCL, A and F, in that order.
    const auto pch = frame;
    const auto pcl = frame->next();
    if (pch->write() && pcl->write()) {
        _pc = uint16(pch->data, pcl->data);
        _sp = pch->addr + 1;
        const auto a = frame->next(2);
        const auto f = frame->next(3);
        if (a->write() && f->write()) {
            _main.a = a->data;
            _main.f = f->data;
            return true;
        }
    }
    return false;
}

void RegsTlcs90::save() {
    static constexpr auto SAVE_SP = SeqTlcs90().stSp(0x0000).nop();
    uint8_t buffer[2];
    _pins->captureWrites(
            SAVE_SP.data(), SAVE_SP.size(), buffer, sizeof(buffer), &_pc);
    _sp = le16(buffer);
    saveRegisters(false);
}

void RegsTlcs90::saveRegisters(bool frame) {
    // The interrupt cleared IFF; the frame's F has the program's
    const auto f = _main.f;
    saveRegs(_main);
    exchangeRegs();
    saveRegs(_alt);
    exchangeRegs();
    if (frame)
        _main.f = f;
    _alt.f = (_alt.f & ~IFF) | (_main.f & IFF);
    static constexpr auto SAVE_INDEX = SeqTlcs90().pushIx().pushIy().nop();
    uint8_t buffer[4];
    _pins->captureWrites(
            SAVE_INDEX.data(), SAVE_INDEX.size(), buffer, sizeof(buffer));
    _ix = be16(buffer + 0);
    _iy = be16(buffer + 2);
}

void RegsTlcs90::exchangeRegs() const {
    static constexpr auto EXCHANGE = SeqTlcs90().exAf().exx();
    _pins->execInst(EXCHANGE.data(), EXCHANGE.size());
}

void RegsTlcs90::saveRegs(reg &regs) const {
    static constexpr auto SAVE_ALL =
            SeqTlcs90().pushAf().pushBc().pushDe().pushHl().nop();
    _pins->captureWrites(
            SAVE_ALL.data(), SAVE_ALL.size(), (uint8_t *)&regs, sizeof(regs));
}

void RegsTlcs90::restore() {
    restoreRegs(_main);
    exchangeRegs();
    restoreRegs(_alt);
    exchangeRegs();
    auto LOAD_ALL = SeqTlcs90().ldIx(_ix).ldIy(_iy).ldSp(_sp);
    if (_main.f & IFF) {
        LOAD_ALL.ei();  // takes effect after JP
    } else {
        LOAD_ALL.di();
    }
    LOAD_ALL.jp(_pc);
    _pins->execInst(LOAD_ALL.data(), LOAD_ALL.size());
}

void RegsTlcs90::restoreRegs(const reg &regs) const {
    // restore() enables interrupts last
    const uint8_t f = regs.f & ~IFF;
    const auto LOAD_ALL = SeqTlcs90()
                                  .popAf(uint16(regs.a, f))
                                  .ldBc(regs.bc())
                                  .ldDe(regs.de())
                                  .ldHl(regs.hl());
    _pins->execInst(LOAD_ALL.data(), LOAD_ALL.size());
}

void RegsTlcs90::helpRegisters() const {
    cli.println("?Reg: PC SP IX IY BC DE HL A F B C D E H L EX EXX");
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
};
constexpr const char *REGS16[] = {
        "PC",  // 9
        "SP",  // 10
        "IX",  // 11
        "IY",  // 12
        "BC",  // 13
        "DE",  // 14
        "HL",  // 15
};
constexpr const char *EXCHANGE[] = {
        "EX",   // 16
        "EXX",  // 17
};

const Regs::RegList *RegsTlcs90::listRegisters(uint_fast8_t n) const {
    static constexpr RegList REG_LIST[] = {
            {REGS8, 8, 1, UINT8_MAX},
            {REGS16, 7, 9, UINT16_MAX},
            {EXCHANGE, 2, 16, 1},
    };
    return n < 3 ? &REG_LIST[n] : nullptr;
}

bool RegsTlcs90::setRegister(uint_fast8_t reg, uint32_t value) {
    switch (reg) {
    case 9:
        _pc = value;
        return true;
    case 10:
        _sp = value;
        break;
    case 11:
        _ix = value;
        break;
    case 12:
        _iy = value;
        break;
    case 13:
        _main.setbc(value);
        break;
    case 14:
        _main.setde(value);
        break;
    case 15:
        _main.sethl(value);
        break;
    case 2:
        _main.a = value;
        break;
    case 1:
        _main.f = value;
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
    case 16:
        swap8(_main.a, _alt.a);
        swap8(_main.f, _alt.f);
        break;
    case 17:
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

// What the bus doesn't show, read by the CPU and written out through A.
uint8_t RegsTlcs90::internal_read(uint16_t addr) const {
    const auto LD = SeqTlcs90().ldAFrom(addr).stA(0x0000).nop();
    uint8_t data;
    _pins->captureWrites(LD.data(), LD.size(), &data, sizeof(data));
    return data;
}

void RegsTlcs90::internal_write(uint16_t addr, uint8_t data) const {
    const auto LD = SeqTlcs90().ldA(data).stA(addr).nop();
    _pins->execInst(LD.data(), LD.size());
}

}  // namespace tlcs90
}  // namespace debugger

// Local Variables:
// mode: c++
// c-basic-offset: 4
// tab-width: 4
// End:
// vim: set ft=cpp et ts=4 sw=4:
