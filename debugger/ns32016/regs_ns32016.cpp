#include "regs_ns32016.h"

#include "debugger.h"
#include "inst_ns32016.h"
#include "mems_ns32016.h"
#include "pins_ns32016.h"
#include "seq_ns32016.h"

namespace debugger {
namespace ns32016 {
namespace {
// clang-format off
//                              1         2         3         4         5         6         7
//                    01234567890123456789012345678901234567890123456789012345678901234567890
const char line1[] = "PC=xxxxxx PSR=xxxx IPSUNZF__LTC MOD=xxxx SB=xxxxxxxx FP=xxxxxxxx";
const char line2[] = "SP0=xxxxxxxx SP1=xxxxxxxx INTBASE=xxxxxxxx";
const char line3[] = "R0=xxxxxxxx R1=xxxxxxxx R2=xxxxxxxx R3=xxxxxxxx";
const char line4[] = "R4=xxxxxxxx R5=xxxxxxxx R6=xxxxxxxx R7=xxxxxxxx";
const char line5[] = "F0=xxxxxxxx F1=xxxxxxxx F2=xxxxxxxx F3=xxxxxxxx";
const char line6[] = "F4=xxxxxxxx F5=xxxxxxxx F6=xxxxxxxx F7=xxxxxxxx FSR=xxxxxxxx";
// clang-format on

// Where the restore sequence reads F0-F7, answered by address.
constexpr uint32_t FLOAD = InstNs32016::PARK_PC + 0x800;

uint32_t le32(const uint8_t *p) {
    return p[0] | (p[1] << 8) | (uint32_t(p[2]) << 16) | (uint32_t(p[3]) << 24);
}

}  // namespace

RegsNs32016::RegsNs32016(PinsNs32016 *pins, MemsNs32016 *mems)
    : _pins(pins),
      _mems(mems),
      _buffer1(line1),
      _buffer2(line2),
      _buffer3(line3) {}

void RegsNs32016::print() const {
    auto status = _buffer1;
    status.hex24(3, _pc);
    status.hex16(14, _psr);
    status.bits(19, _psr, 0x800, "IPSUNZF");
    status.bits(28, _psr, 0x004, "LTC");
    status.hex16(36, _mod);
    status.hex32(44, _sb);
    status.hex32(56, _fp);
    cli.println(status);
    auto stacks = _buffer2;
    stacks.hex32(4, _sp0);
    stacks.hex32(17, _sp1);
    stacks.hex32(34, _intbase);
    cli.println(stacks);
    for (auto l = 0; l < 2; ++l) {
        auto line = _buffer3;
        line.set(l == 0 ? line3 : line4);
        for (auto i = 0; i < 4; ++i)
            line.hex32(3 + 12 * i, _r[4 * l + i]);
        cli.println(line);
    }
    if (_fpuOn) {
        for (auto l = 0; l < 2; ++l) {
            auto line = _buffer3;
            line.set(l == 0 ? line5 : line6);
            for (auto i = 0; i < 4; ++i)
                line.hex32(3 + 12 * i, _f[4 * l + i]);
            if (l == 1)
                line.hex32(52, _fsr);
            cli.println(line);
        }
    }
}

// Parked on the fetch at 0 after reset, in supervisor mode with PSR 0.
// CFG is cleared but for F on the NS32081 board: with F set and no FPU the
// CPU would wait for it forever, and with F clear its instructions trap.
void RegsNs32016::reset() {
    _pc = 0;
    _psr = 0;
    _parkedAt = 0;
    _frame = false;
    _tracing = false;
    const auto seq = SeqNs32016<8>().setcfg(_pins->fpu()).brOrg();
    auto org = _parkedAt;
    _pins->execInst(seq.data(), seq.size(), org, _parkedAt);
    save();
    // Reset leaves these undefined; RETT pops a frame below SP0, and a trap
    // reads its dispatch entry, by aligned words.
    _sp0 &= ~3;
    _sp1 &= ~3;
    _intbase &= ~3;
}

void RegsNs32016::parkInTrap(uint32_t pc, uint16_t mod, uint16_t psr) {
    _pc = pc;
    _mod = mod;
    // A step's trace trap pushed the debugger's T; the program keeps its own.
    if (_tracing) {
        psr = (psr & ~InstNs32016::PSR_T) | (_psr & InstNs32016::PSR_T);
        _tracing = false;
    }
    _psr = psr & ~InstNs32016::PSR_P;
    _parkedAt = InstNs32016::PARK_PC;
    _frame = true;
}

void RegsNs32016::enterHandler(uint32_t handler) {
    _pc = _parkedAt = handler;
    _frame = false;
}

uint32_t RegsNs32016::poppedPsrAt() const {
    const auto sp = (_psr & InstNs32016::PSR_S) ? _sp1 : _sp0;
    return (sp + 6) & InstNs32016::ADDR_MASK;
}

// SP0 first, as the CPU in the trap (or after reset) runs on it, then SP1
// with S set. PC, PSR and MOD come from a trap's frame; SB is lost to the
// trap's module, and is the program module's, as RETT would load it.
void RegsNs32016::save() {
    SeqNs32016<160> seq;
    // BPT and TRC leave I set: no interrupt may break into the sequence.
    seq.bicpsrw(InstNs32016::PSR_I);
    for (uint_fast8_t n = 0; n < 8; ++n)
        seq.storeR(n);
    seq.sprd(InstNs32016::REG_SP);
    seq.sprd(InstNs32016::REG_FP);
    seq.sprd(InstNs32016::REG_INTBASE);
    seq.bispsrw(InstNs32016::PSR_S);
    seq.sprd(InstNs32016::REG_SP);
    seq.bicpsrw(InstNs32016::PSR_S);
    if (!_frame) {
        seq.sprd(InstNs32016::REG_SB);
        seq.sprw(InstNs32016::REG_PSR);
        seq.sprw(InstNs32016::REG_MOD);
    }
    if (_pins->fpu()) {
        seq.sfsr();
        for (uint_fast8_t n = 0; n < 8; ++n)
            seq.storeF(n);
    }
    // With the FPU off SFSR traps: every descriptor reads as module 0, whose
    // program base makes the closing branch the handler.
    const auto handler = _parkedAt + seq.size();
    const PinsNs32016::Keyed keys[] = {
            {8, uint16_t(handler)},
            {10, uint16_t(handler >> 16)},
    };
    seq.brOrg();
    uint8_t buf[96];
    auto org = _parkedAt;
    const auto cap = _pins->captureWrites(
            seq.data(), seq.size(), buf, sizeof(buf), org, org, keys, 2);
    const uint_fast8_t cpu = 48 + (_frame ? 0 : 8);
    _fpuOn = _pins->fpu() && cap != cpu + InstNs32016::FRAME_BYTES;
    if (cap < cpu + (_fpuOn ? 36 : 0)) {
        cli.println("?save: short");
        return;
    }
    const uint8_t *p = buf;
    for (auto &r : _r) {
        r = le32(p);
        p += 4;
    }
    _sp0 = le32(p);
    _fp = le32(p + 4);
    _intbase = le32(p + 8);
    _sp1 = le32(p + 12);
    p += 16;
    if (_frame) {
        _sp0 += InstNs32016::FRAME_BYTES;
        _sb = _mems->read32(_mod);
    } else {
        _sb = le32(p);
        _psr = p[4] | (p[5] << 8);
        _mod = p[6] | (p[7] << 8);
        p += 8;
    }
    if (_fpuOn) {
        _fsr = le32(p);
        p += 4;
        for (auto &f : _f) {
            f = le32(p);
            p += 4;
        }
    }
}

// Set SP1 with S set and SP0 below a frame, then the rest, and RETT pops
// the frame, which the debugger answers with PC, MOD and PSR, and reloads
// SB from MOD, answered too. The CPU parks on the program's fetch.
void RegsNs32016::restore(bool trace) {
    const auto frame = _sp0 - InstNs32016::FRAME_BYTES;
    uint16_t psr = _psr & ~InstNs32016::PSR_P;
    if (trace)
        psr |= InstNs32016::PSR_T;
    SeqNs32016<160> seq;
    seq.bicpsrw(InstNs32016::PSR_I);  // RETT reloads the program's I
    seq.bispsrw(InstNs32016::PSR_S);
    seq.lprd(InstNs32016::REG_SP, _sp1);
    seq.bicpsrw(InstNs32016::PSR_S);
    seq.lprd(InstNs32016::REG_SP, frame);
    seq.lprd(InstNs32016::REG_FP, _fp);
    seq.lprd(InstNs32016::REG_INTBASE, _intbase);
    PinsNs32016::Keyed keys[6 + 16];
    uint_fast8_t nkeys = 0;
    const auto key = [&keys, &nkeys](uint32_t addr, uint16_t data) {
        keys[nkeys++] = PinsNs32016::Keyed{addr & InstNs32016::ADDR_MASK, data};
    };
    key(frame + 0, _pc);
    key(frame + 2, _pc >> 16);
    key(frame + 4, _mod);
    key(frame + 6, psr);
    key(_mod, _sb);
    key(_mod + 2, _sb >> 16);
    if (_fpuOn) {
        seq.lfsr(_fsr);
        for (uint_fast8_t n = 0; n < 8; ++n) {
            const auto at = FLOAD + 4 * n;
            seq.loadF(n, at);
            key(at, _f[n]);
            key(at + 2, _f[n] >> 16);
        }
    }
    for (uint_fast8_t n = 0; n < 8; ++n)
        seq.loadR(n, _r[n]);
    seq.rett();
    auto org = _parkedAt;
    _pins->execInst(seq.data(), seq.size(), org, _pc, keys, nkeys);
    _parkedAt = _pc;
    _frame = false;
    _tracing = trace;
}

void RegsNs32016::helpRegisters() const {
    cli.print("?Reg: PC PSR MOD SB FP SP0 SP1 INTBASE R0-R7");
    if (_fpuOn)
        cli.print(" F0-F7 FSR");
    cli.println();
}

constexpr const char *REGS32[] = {
        "R0",
        "R1",
        "R2",
        "R3",
        "R4",
        "R5",
        "R6",
        "R7",  // 1-8
        "SB",
        "FP",
        "SP0",
        "SP1",
        "INTBASE",  // 9-13
};
constexpr const char *REGS24[] = {
        "PC",  // 14
};
constexpr const char *REGS16[] = {
        "PSR",
        "MOD",  // 15-16
};
constexpr const char *REGSF[] = {
        "F0",
        "F1",
        "F2",
        "F3",
        "F4",
        "F5",
        "F6",
        "F7",
        "FSR",  // 17-25
};

const Regs::RegList *RegsNs32016::listRegisters(uint_fast8_t n) const {
    static constexpr RegList REG_LIST[] = {
            {REGS32, 13, 1, UINT32_MAX},
            {REGS24, 1, 14, InstNs32016::ADDR_MASK},
            {REGS16, 2, 15, UINT16_MAX},
            {REGSF, 9, 17, UINT32_MAX},
    };
    const uint_fast8_t num = _fpuOn ? 4 : 3;
    return n < num ? &REG_LIST[n] : nullptr;
}

bool RegsNs32016::setRegister(uint_fast8_t reg, uint32_t value) {
    if (reg >= 1 && reg <= 8) {
        _r[reg - 1] = value;
    } else if (reg == 9) {
        _sb = value;
    } else if (reg == 10) {
        _fp = value;
    } else if (reg == 11) {
        _sp0 = value;
    } else if (reg == 12) {
        _sp1 = value;
    } else if (reg == 13) {
        _intbase = value;
    } else if (reg == 14) {
        _pc = value;
        return true;
    } else if (reg == 15) {
        _psr = value;
    } else if (reg == 16) {
        _mod = value;
    } else if (reg >= 17 && reg <= 24) {
        _f[reg - 17] = value;
    } else if (reg == 25) {
        _fsr = value;
    }
    return false;
}

}  // namespace ns32016
}  // namespace debugger

// Local Variables:
// mode: c++
// c-basic-offset: 4
// tab-width: 4
// End:
// vim: set ft=cpp et ts=4 sw=4:
