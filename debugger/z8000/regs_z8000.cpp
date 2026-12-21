#include "regs_z8000.h"

#include "debugger.h"
#include "inst_z8000.h"
#include "pins_z8000.h"
#include "seq_z8000.h"

namespace debugger {
namespace z8000 {
namespace {
// clang-format off
//                              1         2         3         4         5         6         7
//                    01234567890123456789012345678901234567890123456789012345678901234567890
const char line1[] = "PC=xxxx          FCW=SEVN CZSPDH  PSAP=xxxx                   NSP=xxxx";
// The Z8001's, with segments; G is SEG.
const char line1s[] = "PC=xx:xxxx       FCW=GSEVN CZSPDH PSAP=xx:xxxx       NSP=xx:xxxx";
const char line2[] = "R0=xxxx  R1=xxxx  R2=xxxx  R3=xxxx  R4=xxxx  R5=xxxx  R6=xxxx  R7=xxxx";
const char line3[] = "R8=xxxx  R9=xxxx R10=xxxx R11=xxxx R12=xxxx R13=xxxx R14=xxxx  SP=xxxx";
// Segmented mode's, SP is RR14.
const char line3s[] = "R8=xxxx  R9=xxxx R10=xxxx R11=xxxx R12=xxxx R13=xxxx  SP=xx:xxxx";
// clang-format on

// Where the save sequences store; captured, never in memory.
constexpr uint16_t STORE = 0xF000;

// A segment word (segment number in bits 14-8) as seg<<16, and back.
constexpr uint32_t segmentOf(uint16_t word) {
    return uint32_t((word >> 8) & 0x7F) << 16;
}
constexpr uint16_t segmentWord(uint32_t addr) {
    return ((addr >> 16) & 0x7F) << 8;
}

void segOff(CharBuffer &buffer, uint_fast8_t pos, uint32_t addr) {
    buffer.hex8(pos, addr >> 16);
    buffer.hex16(pos + 3, addr);
}
}  // namespace

RegsZ8000::RegsZ8000(PinsZ8000 *pins)
    : _pins(pins),
      _buffer1(pins->segmented() ? line1s : line1),
      _buffer2(line2),
      _buffer3(line3),
      _buffer3s(line3s) {}

bool RegsZ8000::normalMode() const {
    return (_fcw & InstZ8000::FCW_SN) == 0;
}

// A Z8001 program in normal mode, or nonsegmented, sees NSPSEG as R14.
bool RegsZ8000::programR14() const {
    return _pins->segmented() &&
           (normalMode() || (_fcw & InstZ8000::FCW_SEG) == 0);
}

// The system stack: R15, with the Z8001's segment in R14.
uint32_t RegsZ8000::ssp() const {
    return _pins->segmented() ? segmentOf(_r[14]) | _r[15] : _r[15];
}

void RegsZ8000::setR14(uint16_t v) {
    if (programR14()) {
        _nspseg = v;
        _nsp = segmentOf(v) | uint16_t(_nsp);
    } else {
        _r[14] = v;
    }
}

void RegsZ8000::setR15(uint16_t v) {
    if (normalMode()) {
        _nsp = (_nsp & ~uint32_t(UINT16_MAX)) | v;
    } else {
        _r[15] = v;
    }
}

void RegsZ8000::print() const {
    auto status = _buffer1;
    // The stack pointer the program can't see.
    const auto other = normalMode() ? ssp() : _nsp;
    // Its '=' under R7='s, the Z8001's under R6='s.
    const auto label = _pins->segmented() ? 53 : 62;
    if (normalMode()) {
        status[label] = 'S';
        status[label + 1] = 'S';
    }
    if (_pins->segmented()) {
        segOff(status, 3, _pc);
        status.bits(21, _fcw, 0x8000, "GSEVN");
        status.bits(27, _fcw, 0x0080, "CZSPDH");
        segOff(status, 39, _psap);
        segOff(status, 57, other);
    } else {
        status.hex16(3, _pc);
        status.bits(21, _fcw, 0x4000, "SEVN");
        status.bits(26, _fcw, 0x0080, "CZSPDH");
        status.hex16(39, _psap);
        status.hex16(66, other);
    }
    cli.println(status);
    _pins->idle();
    auto low = _buffer2;
    const auto segmented = _pins->segmented() && (_fcw & InstZ8000::FCW_SEG);
    auto high = segmented ? _buffer3s : _buffer3;
    for (auto i = 0; i < 8; ++i) {
        low.hex16(3 + 9 * i, _r[i]);
        if (i < (segmented ? 6 : 7))
            high.hex16(3 + 9 * i, _r[8 + i]);
    }
    if (segmented) {
        segOff(high, 57, normalMode() ? _nsp : ssp());
    } else {
        high.hex16(3 + 9 * 6, programR14() ? _nspseg : _r[14]);
        high.hex16(3 + 9 * 7, normalMode() ? _nsp : _r[15]);
    }
    cli.println(low);
    _pins->idle();
    cli.println(high);
    _pins->idle();
}

void RegsZ8000::save() {
    // A JR $+2 ends each sequence so the CPU refetches the exit after the
    // stores.
    static constexpr auto SAVE_ALL = SeqZ8000().ldmTo(STORE, 16).jrNext();
    static constexpr auto SAVE_CONTROL = SeqZ8000()
                                                 .ldctlFrom(0, SeqZ8000::NSP)
                                                 .ldctlFrom(1, SeqZ8000::PSAP)
                                                 .ldmTo(STORE, 2)
                                                 .jrNext();
    const auto parked = _parkedAt;
    auto org = parked;
    uint8_t buffer[32];
    if (_pins->segmented()) {
        saveSegmented(buffer, org);
    } else {
        _pins->captureWrites(SAVE_ALL.data(), SAVE_ALL.size(), buffer, 32, org);
        for (auto i = 0; i < 16; ++i)
            _r[i] = be16(buffer + 2 * i);
        _pins->captureWrites(
                SAVE_CONTROL.data(), SAVE_CONTROL.size(), buffer, 4, org);
        _nsp = be16(buffer + 0);
        _psap = be16(buffer + 2) & 0xFF00;  // the offset's low byte is 0
        // Back to the park, restoring R0 and R1.
        const auto BACK = SeqZ8000().ldR(0, _r[0]).ldR(1, _r[1]).jp(parked);
        _pins->execInst(BACK.data(), BACK.size(), org, parked);
    }
    _parkedAt = org;
    // The program's SSP is above the frame the debugger's trap pushed.
    if (_frame) {
        _r[15] += 2 * _pins->frameWords();
        _frame = false;
    }
}

// The same in segmented mode (the Z8001's): long addresses, and NSP and
// PSAP take two words.
void RegsZ8000::saveSegmented(uint8_t *buffer, uint32_t &org) {
    static constexpr auto SAVE_ALL = SeqZ8000().ldmToSeg(STORE, 16).jrNext();
    static constexpr auto SAVE_CONTROL =
            SeqZ8000()
                    .ldctlFrom(0, SeqZ8000::NSPSEG)
                    .ldctlFrom(1, SeqZ8000::NSP)
                    .ldctlFrom(2, SeqZ8000::PSAPSEG)
                    .ldctlFrom(3, SeqZ8000::PSAP)
                    .ldmToSeg(STORE, 4)
                    .jrNext();
    const auto parked = _parkedAt;
    _pins->captureWrites(SAVE_ALL.data(), SAVE_ALL.size(), buffer, 32, org);
    for (auto i = 0; i < 16; ++i)
        _r[i] = be16(buffer + 2 * i);
    _pins->captureWrites(
            SAVE_CONTROL.data(), SAVE_CONTROL.size(), buffer, 8, org);
    _nspseg = be16(buffer + 0);
    _nsp = segmentOf(_nspseg) | be16(buffer + 2);
    // The offset's low byte is 0.
    _psap = segmentOf(be16(buffer + 4)) | (be16(buffer + 6) & 0xFF00);
    const auto BACK = SeqZ8000()
                              .ldR(0, _r[0])
                              .ldR(1, _r[1])
                              .ldR(2, _r[2])
                              .ldR(3, _r[3])
                              .jpSeg(parked);
    _pins->execInst(BACK.data(), BACK.size(), org, parked);
}

void RegsZ8000::restore() {
    if (_pins->segmented()) {
        restoreSegmented();
        return;
    }
    // Control registers, then LDM for the general registers, then LDPS for
    // the FCW and PC, so the program's mode starts with its first
    // instruction.
    const uint16_t org16 = _parkedAt;
    constexpr auto code = [](uint16_t nsp, uint16_t psap, uint16_t block,
                                  uint16_t ps) {
        return SeqZ8000()
                .ldR(0, nsp)
                .ldctlR0(SeqZ8000::NSP)
                .ldR(0, psap)
                .ldctlR0(SeqZ8000::PSAP)
                .ldmFrom(block, 16)
                .ldps(ps);
    };
    constexpr auto codeLen = code(0, 0, 0, 0).size();
    const uint16_t block = org16 + codeLen;
    const uint16_t ps = block + 32;
    const auto seq =
            code(_nsp, _psap, block, ps).words(_r, 16).be16(_fcw).be16(_pc);
    auto org = _parkedAt;
    _pins->execInst(seq.data(), seq.size(), org, _pc);
    park(_pc, org);
}

// The same in segmented mode: control registers take two words, and
// LDPS's block is four (reserved, FCW, PC segment, PC offset).
void RegsZ8000::restoreSegmented() {
    const uint32_t org = _parkedAt;
    constexpr auto code = [](uint16_t nspSeg, uint16_t nspOff, uint32_t psap,
                                  uint32_t block, uint32_t ps) {
        return SeqZ8000()
                .ldR(0, nspSeg)
                .ldctlR0(SeqZ8000::NSPSEG)
                .ldR(0, nspOff)
                .ldctlR0(SeqZ8000::NSP)
                .ldR(0, segmentWord(psap))
                .ldctlR0(SeqZ8000::PSAPSEG)
                .ldR(0, psap)
                .ldctlR0(SeqZ8000::PSAP)
                .ldmFromSeg(block, 16)
                .ldpsSeg(ps);
    };
    constexpr auto codeLen = code(0, 0, 0, 0, 0).size();
    const uint32_t block = org + codeLen;
    const uint32_t ps = block + 32;
    const auto seq = code(_nspseg, _nsp, _psap, block, ps)
                             .words(_r, 16)
                             .be16(0)  // reserved
                             .be16(_fcw)
                             .be16(segmentWord(_pc))
                             .be16(_pc);
    auto at = org;
    _pins->execInst(seq.data(), seq.size(), at, _pc);
    park(_pc, at);
}

void RegsZ8000::helpRegisters() const {
    cli.println("?Reg: PC FCW NSP PSAP R0-R15 RH0-RH7 RL0-RL7 RR0-RR14");
}

constexpr const char *REGS16[] = {
        "R0",
        "R1",
        "R2",
        "R3",
        "R4",
        "R5",
        "R6",
        "R7",  // 1-8
        "R8",
        "R9",
        "R10",
        "R11",
        "R12",
        "R13",
        "R14",
        "R15",  // 9-16
        "PC",
        "FCW",
        "NSP",
        "PSAP",  // 17-20
};
constexpr const char *REGS8[] = {
        "RH0",
        "RH1",
        "RH2",
        "RH3",
        "RH4",
        "RH5",
        "RH6",
        "RH7",  // 21-28
        "RL0",
        "RL1",
        "RL2",
        "RL3",
        "RL4",
        "RL5",
        "RL6",
        "RL7",  // 29-36
};
constexpr const char *REGS32[] = {
        "RR0",
        "RR2",
        "RR4",
        "RR6",
        "RR8",
        "RR10",
        "RR12",
        "RR14",  // 37-44
};

const Regs::RegList *RegsZ8000::listRegisters(uint_fast8_t n) const {
    static constexpr RegList REG_LIST[] = {
            {REGS16, 20, 1, UINT16_MAX},
            {REGS8, 16, 21, UINT8_MAX},
            {REGS32, 8, 37, UINT32_MAX},
    };
    // The Z8001's PC, NSP and PSAP are seg<<16|off.
    static constexpr RegList REG_LIST_SEG[] = {
            {REGS16, 16, 1, UINT16_MAX},
            {REGS16 + 16, 1, 17, 0x7FFFFF},
            {REGS16 + 17, 1, 18, UINT16_MAX},
            {REGS16 + 18, 2, 19, 0x7FFFFF},
            {REGS8, 16, 21, UINT8_MAX},
            {REGS32, 8, 37, UINT32_MAX},
    };
    if (_pins->segmented())
        return n < 6 ? &REG_LIST_SEG[n] : nullptr;
    return n < 3 ? &REG_LIST[n] : nullptr;
}

bool RegsZ8000::setRegister(uint_fast8_t reg, uint32_t value) {
    // R14 and R15, alone or as RR14, are the program's view.
    if (reg == 15) {
        setR14(value);
    } else if (reg == 16) {
        setR15(value);
    } else if (reg == 44) {
        setR14(value >> 16);
        setR15(value);
    } else if (reg >= 1 && reg <= 16) {
        _r[reg - 1] = value;
    } else if (reg == 17) {
        _pc = value;
        return true;
    } else if (reg == 18) {
        _fcw = value;
    } else if (reg == 19) {
        _nsp = value;
        _nspseg = (_nspseg & ~0x7F00) | segmentWord(value);
    } else if (reg == 20) {
        _psap = value & 0x7FFF00;
    } else if (reg >= 21 && reg <= 28) {
        auto &r = _r[reg - 21];
        r = uint16(value, lo(r));
    } else if (reg >= 29 && reg <= 36) {
        auto &r = _r[reg - 29];
        r = uint16(hi(r), value);
    } else if (reg >= 37 && reg <= 44) {
        const auto i = (reg - 37) * 2;
        _r[i] = value >> 16;
        _r[i + 1] = value;
    }
    return false;
}

}  // namespace z8000
}  // namespace debugger

// Local Variables:
// mode: c++
// c-basic-offset: 4
// tab-width: 4
// End:
// vim: set ft=cpp et ts=4 sw=4:
