#include "regs_z380.h"

#include "debugger.h"
#include "inst_z380.h"
#include "mems_z380.h"
#include "pins_z380.h"
#include "seq_z380.h"

namespace debugger {
namespace z380 {
namespace {
// clang-format off
//                              1         2         3         4         5         6         7
//                    01234567890123456789012345678901234567890123456789012345678901234567890
const char line1[] = "     PC=xxxxxxxx SP=xxxxxxxx SR=Y0_X0_M0_______";
const char line2[] = "A=xx BC=xxxxxxxx DE=xxxxxxxx HL=xxxxxxxx IX=xxxxxxxx IY=xxxxxxxx";
const char line3[] = "A'xx BC'xxxxxxxx DE'xxxxxxxx HL'xxxxxxxx IX'xxxxxxxx IY'xxxxxxxx";
const char line4[] = "F=SZ1H1VNC F'SZ1H1VNC I=xxxxxxxx R=xx";
// clang-format on

// The low and high 16-bit halves, each little endian.
constexpr uint32_t le32(const uint8_t *lo, const uint8_t *hi) {
    return static_cast<uint32_t>(hi[1]) << 24 |
           static_cast<uint32_t>(hi[0]) << 16 |
           static_cast<uint32_t>(lo[1]) << 8 | lo[0];
}

// A sequence that runs off its end must end on a word boundary: the read
// that ends it is a word fetch at an even address. |seq| is a call of the
// function that builds it, whose length its arguments don't change.
#define ASSERT_EVEN(seq) static_assert((seq).size() % 2 == 0, #seq " is odd")
}  // namespace

RegsZ380::RegsZ380(PinsZ380 *pins, MemsZ380 *mems)
    : _pins(pins),
      _mems(mems),
      _buffer1(line1),
      _buffer2(line2),
      _buffer3(line3),
      _buffer4(line4) {}

// Only the set the SR selects; the other banks are reached through '='.
void RegsZ380::print() const {
    const auto &bank = live();
    const auto a = afp(_sr), b = alt(_sr);
    auto b2 = _buffer2;
    b2.hex8(2, bank.a[a]);
    b2.hex32(8, bank.bc[b]);
    b2.hex32(20, bank.de[b]);
    b2.hex32(32, bank.hl[b]);
    b2.hex32(44, ix());
    b2.hex32(56, iy());
    cli.println(b2);
    _pins->idle();
    auto b3 = _buffer3;
    b3.hex8(2, bank.a[a ^ 1]);
    b3.hex32(8, bank.bc[b ^ 1]);
    b3.hex32(20, bank.de[b ^ 1]);
    b3.hex32(32, bank.hl[b ^ 1]);
    b3.hex32(44, ix(1));
    b3.hex32(56, iy(1));
    cli.println(b3);
    _pins->idle();
    auto b1 = _buffer1;
    b1.hex32(8, _pc);
    b1.hex32(20, _sp);
    // SR, one character per field: banks with ' for the prime sides,
    // then XM LW IEF1 IM LCK AFP, _ where clear.
    const auto flag = [&](uint_fast8_t pos, uint32_t bit, char c) {
        b1[pos] = (_sr & bit) ? c : '_';
    };
    b1[33] = '0' + iyBank(_sr);
    flag(34, UINT32_C(1) << 24, '\'');
    b1[36] = '0' + ixBank(_sr);
    flag(37, UINT32_C(1) << 16, '\'');
    b1[39] = '0' + mainBank(_sr);
    flag(40, UINT32_C(1) << 8, '\'');
    flag(41, SR_XM, 'X');
    flag(42, SR_LW, 'L');
    flag(43, 0x20, 'I');
    b1[44] = '0' + ((_sr >> 3) & 3);
    flag(45, 0x02, 'L');
    flag(46, 0x01, '\'');
    cli.println(b1);
    _pins->idle();
    auto b4 = _buffer4;
    b4.bits(2, bank.f[a], 0x80, b4 + 2);
    b4.bits(13, bank.f[a ^ 1], 0x80, b4 + 13);
    b4.hex32(24, _i);
    b4.hex8(35, _r);
    cli.println(b4);
    _pins->idle();
}

// JP |addr|, with DDIR IW for a 32-bit target in Extended mode.
void RegsZ380::jumpTo(SeqZ380 &seq, uint32_t addr) const {
    if (extended()) {
        seq.jp32(addr);
    } else {
        seq.jp(addr);
    }
}

uint32_t RegsZ380::fingerprint() const {
    const auto &bank = live();
    const auto a = afp(_sr), b = alt(_sr);
    uint32_t h = 0;
    for (const uint32_t v : {_pc, _sp, uint32_t(bank.a[a]) << 8 | bank.f[a],
                 bank.bc[b], bank.de[b], bank.hl[b], ix(), iy()})
        h = (h << 5 | h >> 27) ^ v;
    return h;
}

// The reading of the push that XM says, else whichever reading was valid.
void RegsZ380::selectFrame() {
    const auto &f = _frames[extended() ? (_frames[1].valid ? 1 : 0)
                                       : (_frames[0].valid ? 0 : 1)];
    _pc = f.pc;
    _frameAddr = f.addr;
}

void RegsZ380::updateMode() const {
    _mems->setMode(extended(), (_sr & SR_LW) != 0);
}

// One bank, both sides. Word mode (save() clears LW), so every PUSH is one
// 16-bit write; SWAP brings the "z" extension down and puts it back. The
// prefetch reaches the end of the window before the last write lands, so
// the sequence ends in a jump that fetches the exit again after it.
void RegsZ380::saveBank(uint_fast8_t bank, uint32_t &org) {
    constexpr auto build = [](uint8_t dsr) {
        return SeqZ380()
                .ldctlDsr(dsr)  // bank, primary BC/DE/HL
                .pushAf()       // the side AFP selects
                .pushBc32()
                .pushDe32()
                .pushHl32()
                .exAf()
                .pushAf()
                .exAf()
                .ldctlDsr(dsr | 1)  // bank|ALT
                .pushBc32()
                .pushDe32()
                .pushHl32()
                .jrNext();
    };
    ASSERT_EVEN(build(0));
    const auto SAVE_BANK = build(bank << 1);
    uint8_t buf[28];
    _pins->captureWrites(
            SAVE_BANK.data(), SAVE_BANK.size(), buf, sizeof(buf), org);
    auto &r = _bank[bank];
    const auto a = afp(_srCpu);
    r.f[a] = buf[0], r.a[a] = buf[1];
    r.bc[0] = le32(buf + 2, buf + 4);
    r.de[0] = le32(buf + 6, buf + 8);
    r.hl[0] = le32(buf + 10, buf + 12);
    r.f[a ^ 1] = buf[14], r.a[a ^ 1] = buf[15];
    r.bc[1] = le32(buf + 16, buf + 18);
    r.de[1] = le32(buf + 20, buf + 22);
    r.hl[1] = le32(buf + 24, buf + 26);
}

// IX or IY (|prefix| DD or FD) in every bank and side, through XSR or YSR.
void RegsZ380::saveIndex(uint32_t (&reg)[4][2], uint8_t prefix, uint32_t &org) {
    SeqZ380 seq;
    for (uint8_t n = 0; n < 8; ++n)  // bank<<1|prime
        seq.ldctlIndex(prefix, n).pushIndex32(prefix);
    seq.jrNext();
    uint8_t buf[32];
    _pins->captureWrites(seq.data(), seq.size(), buf, sizeof(buf), org);
    for (uint_fast8_t n = 0; n < 8; ++n)
        reg[n >> 1][n & 1] = le32(buf + n * 4, buf + n * 4 + 2);
}

void RegsZ380::save() {
    // HL and the Select Register first, each 16-bit half pushed as a word
    // under DDIR W, since the program may have left Long Word mode on;
    // then RESC LW so the rest runs in Word mode. restore() puts the SR
    // back last. None of these touches the flags. DI keeps interrupts out
    // of the save; an NMI has cleared IEF1 already, and DI would clear the
    // IEF2 its RETN restores IEF1 from.
    constexpr auto buildEntry = [](bool nmi) {
        auto seq = SeqZ380()
                           .ddirW()
                           .pushHl()  // captured
                           .swapHl()
                           .ddirW()
                           .pushHl()  // captured
                           .ddirLw()
                           .ldctlHlSr()  // all 32 bits
                           .ddirW()
                           .pushHl()  // captured
                           .swapHl()
                           .ddirW()
                           .pushHl()  // captured
                           .rescLw();
        if (nmi) {
            seq.nop();
        } else {
            seq.di();
        }
        seq.nop();  // pads to a word
        return seq.jrNext();
    };
    ASSERT_EVEN(buildEntry(false));
    ASSERT_EVEN(buildEntry(true));
    const auto ENTRY = buildEntry(_vector == NMI);
    // CALL pushes the resume point, the origin plus its length: 2 bytes
    // in Native mode, 4 in Extended mode.
    static constexpr auto PUSH_PC = SeqZ380().call(0x8000);
    uint8_t buffer[8];
    const auto parked = parkedAt();
    auto org = parked;
    _pins->captureWrites(ENTRY.data(), ENTRY.size(), buffer, 8, org);
    const auto hl = le32(buffer + 0, buffer + 2);
    _sr = _srCpu = le32(buffer + 4, buffer + 6);
    if (_vector != NONE)
        selectFrame();  // now that XM is known
    const auto pcSize = this->pcSize();
    const auto addr = _pins->captureWrites(
            PUSH_PC.data(), PUSH_PC.size(), buffer, pcSize, org, 0x8000);
    switch (_vector) {
    case NONE: {
        // The four pushes of ENTRY moved SP too.
        _sp = spPlus(addr, pcSize + 8);
        // Extended mode pushes two words, the low one first as measured;
        // still, tell them apart by where the first one went.
        const auto lowFirst = _pins->firstWrite() == addr;
        const uint32_t pushed = pcSize == 2 ? le16(buffer)
                                : lowFirst  ? le32(buffer, buffer + 2)
                                            : le32(buffer + 2, buffer);
        _pc = pushed - PUSH_PC.size() - ENTRY.size();
        if (!extended())
            _pc &= UINT16_MAX;
        break;
    }
    case RST:
    case NMI:
        _sp = spPlus(_frameAddr, pcSize);  // above the pushed PC
        break;
    }
    for (uint_fast8_t bank = 0; bank < 4; ++bank)
        saveBank(bank, org);
    live().hl[alt(_sr)] = hl;  // ENTRY used it
    saveIndex(_ix, SeqZ380::IX, org);
    saveIndex(_iy, SeqZ380::IY, org);
    // The selections back as they were, then I and R. LD A,R has no bus
    // transfer of its own, so the value is read back through a captured
    // LD (HL),A.
    constexpr auto buildOthers = [](uint32_t sr) {
        return SeqZ380()
                .ldctlDsr(sr >> 8)
                .ldctlIndex(SeqZ380::IX, sr >> 16)
                .ldctlIndex(SeqZ380::IY, sr >> 24)
                .ddirLw()
                .ldHlI()  // with its extension Iz
                .pushHl()
                .swapHl()
                .pushHl()
                .ldAR()
                .ldAtHlA()  // captured, reads back R
                .jrNext();
    };
    ASSERT_EVEN(buildOthers(0));
    const auto SAVE_OTHERS = buildOthers(_srCpu);
    uint8_t others[5];
    _pins->captureWrites(SAVE_OTHERS.data(), SAVE_OTHERS.size(), others,
            sizeof(others), org);
    _i = le32(others + 0, others + 2);
    _r = others[4];
    // Leave the CPU parked back where it was, so that between operations
    // "parked at parkedAt()" holds everywhere.
    SeqZ380 jp;
    jumpTo(jp, parked);
    _pins->execInst(jp.data(), jp.size(), org, parked);
    if (_vector == NONE)
        _parkedAddr = org;
    updateMode();
}

// The chip leaves SP, I and the bank 0 extensions as they were at power-up,
// though Table 7 has them cleared, and Z80 code with a stray HLz reaches
// far outside its 64K through (HL). Give them the documented values.
void RegsZ380::reset() {
    _sp = 0;
    _i = 0;
    for (uint_fast8_t p = 0; p < 2; ++p) {
        auto &b = _bank[0];
        b.bc[p] &= UINT16_MAX;
        b.de[p] &= UINT16_MAX;
        b.hl[p] &= UINT16_MAX;
        _ix[0][p] &= UINT16_MAX;
        _iy[0][p] &= UINT16_MAX;
    }
}

// One bank, both sides. F has no load instruction of its own, so both AF
// come back through real POPs of words staged just below the stack:
// injection answers only reads inside the window, and the stack is
// elsewhere.
void RegsZ380::restoreBank(uint_fast8_t bank, uint32_t &org) const {
    const auto &r = _bank[bank];
    const auto a = afp(_srCpu);  // the side the first POP AF lands in
    const uint32_t scratch = spPlus(_sp, -4);
    const uint8_t staged[] = {r.f[a], r.a[a], r.f[a ^ 1], r.a[a ^ 1]};
    for (uint_fast8_t i = 0; i < sizeof(staged); ++i)
        _mems->write_byte(spPlus(scratch, i), staged[i]);
    constexpr auto build = [](const Bank &r, uint8_t dsr, uint32_t sp) {
        return SeqZ380()
                .ldctlDsr(dsr | 1)  // bank|ALT
                .ldBc32(r.bc[1])
                .ldDe32(r.de[1])
                .ldHl32(r.hl[1])
                .ldctlDsr(dsr)  // bank
                .ldBc32(r.bc[0])
                .ldDe32(r.de[0])
                .ldHl32(r.hl[0])
                .ldSp32(sp)
                .popAf()
                .exAf()
                .popAf()
                .exAf()
                .nop()      // pads to a word
                .jrNext();  // exit after the POPs
    };
    ASSERT_EVEN(build(Bank{}, 0, 0));
    const auto RESTORE_BANK = build(r, bank << 1, scratch);
    _pins->execInst(RESTORE_BANK.data(), RESTORE_BANK.size(), org);
}

void RegsZ380::restoreIndex(
        const uint32_t (&reg)[4][2], uint8_t prefix, uint32_t &org) const {
    SeqZ380 seq;
    for (uint8_t n = 0; n < 8; ++n)  // bank<<1|prime
        seq.ldctlIndex(prefix, n).ldIndex32(prefix, reg[n >> 1][n & 1]);
    _pins->execInst(seq.data(), seq.size(), org);
}

void RegsZ380::restore() {
    constexpr auto build = [](uint8_t r, uint32_t i) {
        return SeqZ380()
                .ldA(r)
                .ldRA()
                .ldHl32(i)
                .ddirLw()
                .ldIHl()
                .nop();  // pads to a word
    };
    ASSERT_EVEN(build(0, 0));
    const auto LD_OTHERS = build(_r, _i);
    auto org = parkedAt();
    _pins->execInst(LD_OTHERS.data(), LD_OTHERS.size(), org);
    restoreIndex(_ix, SeqZ380::IX, org);
    restoreIndex(_iy, SeqZ380::IY, org);
    for (uint_fast8_t bank = 0; bank < 4; ++bank)
        restoreBank(bank, org);
    // Return the way the vector was taken: the pushed PC may have been
    // edited, so write it back first.
    auto sp = _sp;
    if (_vector == NMI) {
        sp = spPlus(sp, -static_cast<int32_t>(pcSize()));
        for (uint_fast8_t i = 0; i < pcSize(); ++i)
            _mems->write_byte(spPlus(sp, i), _pc >> (i * 8));
    }
    // The selections last, as edited, through the byte forms of LDCTL so
    // that no bank's HL carries the SR: then Long Word mode, the one mode
    // bit the debugger changed, HL as selected, and SP. XM goes on only if
    // edited so (only reset clears it); IM is untouched; IEF1 comes back
    // with EI, or after an NMI, from IEF2 by RETN.
    const auto hl = live().hl[alt(_sr)];
    auto seq = SeqZ380()
                       .ldctlDsr(_sr >> 8)
                       .ldctlIndex(SeqZ380::IX, _sr >> 16)
                       .ldctlIndex(SeqZ380::IY, _sr >> 24);
    if (afp(_sr) != afp(_srCpu))
        seq.exAf();
    if ((_sr & SR_XM) && !(_srCpu & SR_XM))
        seq.setcXm();
    if (_sr & SR_LW)
        seq.setcLw();
    seq.ldHl32(hl).ldSp32(sp);
    if (_vector == NMI) {
        seq.retn();
    } else {
        if (_sr & SR_IEF1)
            seq.ei();  // takes effect after the jump
        jumpTo(seq, _pc);
    }
    _vector = NONE;
    _pins->execInst(seq.data(), seq.size(), org, _pc);
    _parkedAddr = org;  // the fetch of the PC, as the bus showed it
}

void RegsZ380::helpRegisters() const {
    cli.println("?Reg: PC SP SR I R IX IY BC DE HL A F B C D E H L");
    cli.println("      EX EXX MB XB YB IXP IYP XM LW");
}

namespace {
constexpr const char *REGS8[] = {
        "F",  // 1
        "A",  // 2
        "B",  // 3
        "C",  // 4
        "D",  // 5
        "E",  // 6
        "H",  // 7
        "L",  // 8
        "R",  // 9
};
constexpr const char *REGS32[] = {
        "I",   // 10
        "PC",  // 11
        "SP",  // 12
        "SR",  // 13
        "BC",  // 14
        "DE",  // 15
        "HL",  // 16
        "IX",  // 17
        "IY",  // 18
};
constexpr const char *EXCHANGE[] = {
        "EX",   // 19
        "EXX",  // 20
};
constexpr const char *BANKS[] = {
        "MB",  // 21: MAINBANK
        "XB",  // 22: IXBANK
        "YB",  // 23: IYBANK
};
constexpr const char *SIDES[] = {
        "IXP",  // 26
        "IYP",  // 27
};
constexpr const char *MODES[] = {
        "XM",  // 91: Extended mode, which only reset clears
        "LW",  // 92: Long Word mode
};

void setHi(uint32_t &r, uint8_t v) {
    r = (r & ~UINT32_C(0xFF00)) | (static_cast<uint32_t>(v) << 8);
}
void setLo(uint32_t &r, uint8_t v) {
    r = (r & ~UINT32_C(0xFF)) | v;
}
void setBits(uint32_t &r, uint_fast8_t pos, uint32_t mask, uint32_t v) {
    r = (r & ~(mask << pos)) | ((v & mask) << pos);
}
}  // namespace

const Regs::RegList *RegsZ380::listRegisters(uint_fast8_t n) const {
    static constexpr RegList REG_LIST[] = {
            {REGS8, 9, 1, UINT8_MAX},
            {REGS32, 9, 10, UINT32_MAX},
            {EXCHANGE, 2, 19, 1},
            {BANKS, 3, 21, 3},
            {SIDES, 2, 26, 1},
            {MODES, 2, 91, 1},
    };
    return n < sizeof(REG_LIST) / sizeof(REG_LIST[0]) ? &REG_LIST[n] : nullptr;
}

bool RegsZ380::setRegister(uint_fast8_t reg, uint32_t value) {
    auto &bank = live();
    const auto a = afp(_sr), b = alt(_sr);
    switch (reg) {
    case 1:
        bank.f[a] = value;
        break;
    case 2:
        bank.a[a] = value;
        break;
    case 3:
        setHi(bank.bc[b], value);
        break;
    case 4:
        setLo(bank.bc[b], value);
        break;
    case 5:
        setHi(bank.de[b], value);
        break;
    case 6:
        setLo(bank.de[b], value);
        break;
    case 7:
        setHi(bank.hl[b], value);
        break;
    case 8:
        setLo(bank.hl[b], value);
        break;
    case 9:
        _r = value;
        break;
    case 10:
        _i = value;
        break;
    case 11:
        _pc = value;
        return true;
    case 12:
        _sp = value;
        break;
    case 13:
        // The mode bits stay the CPU's, but for Long Word mode.
        _sr = (value & ~SR_FIXED) | (_sr & SR_FIXED);
        updateMode();
        break;
    case 14:
        bank.bc[b] = value;
        break;
    case 15:
        bank.de[b] = value;
        break;
    case 16:
        bank.hl[b] = value;
        break;
    case 17:
        ix() = value;
        break;
    case 18:
        iy() = value;
        break;
    case 19:  // EX AF,AF' flips AFP
        _sr ^= 1;
        break;
    case 20:  // EXX flips ALT
        _sr ^= UINT32_C(1) << 8;
        break;
    case 21:
        setBits(_sr, 9, 3, value);
        break;
    case 22:
        setBits(_sr, 17, 3, value);
        break;
    case 23:
        setBits(_sr, 25, 3, value);
        break;
    case 26:
        setBits(_sr, 16, 1, value);
        break;
    case 27:
        setBits(_sr, 24, 1, value);
        break;
    case 91:  // SETC XM on resume; nothing leaves Extended mode but reset
        if (value)
            _sr |= SR_XM;
        updateMode();
        break;
    case 92:
        setBits(_sr, 6, 1, value);
        updateMode();
        break;
    }
    return false;
}

}  // namespace z380
}  // namespace debugger

// Local Variables:
// mode: c++
// c-basic-offset: 4
// tab-width: 4
// End:
// vim: set ft=cpp et ts=4 sw=4:
