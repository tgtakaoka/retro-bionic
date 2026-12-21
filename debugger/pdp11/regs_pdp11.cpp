#include "regs_pdp11.h"

#include <dec_float.h>
#include <str_buffer.h>
#include "debugger.h"
#include "inst_pdp11.h"
#include "mems_pdp11.h"
#include "pins_pdp11.h"
#include "seq_pdp11.h"

namespace debugger {
namespace pdp11 {
namespace {
// clang-format off
//                              1         2         3         4         5
//                    0123456789012345678901234567890123456789012345678901234567890
const char line1[] = "PC=xxxxxx SP=xxxxxx PS=xxx TNZVC";
const char line1f[] = "PC=xxxxxx SP=xxxxxx PS=xxx TNZVC FPS=xxxxxx DLT_NZVC";
const char line2[] = "R0=xxxxxx R1=xxxxxx R2=xxxxxx R3=xxxxxx R4=xxxxxx R5=xxxxxx";
// The left column of the accumulators, so the right one lines up.
constexpr auto ac_width = 26;
// clang-format on

// Where the save sequence stores; captured, never in memory. The CPU
// reads it before each write.
constexpr uint16_t STORE = 0177000;
}  // namespace

RegsPdp11::RegsPdp11(PinsPdp11 *pins, FpMode *mems, bool fpu, bool mmu)
    : _pins(pins),
      _mems(mems),
      _fpu(fpu),
      _mmu(mmu),
      _buffer1(fpu ? line1f : line1),
      _buffer2(line2) {}

void RegsPdp11::print() const {
    auto status = _buffer1;
    status.oct18(3, _pc);
    status.oct18(13, _sp);
    status.oct3(23, _ps >> 6);
    status.oct6(24, _ps);
    status.bits(27, _ps, InstPdp11::PSW_T, "TNZVC");
    if (_fpu) {
        status.oct18(37, _fps);
        status.bits(44, _fps, InstPdp11::FPS_FD, "DLT_NZVC");
    }
    cli.println(status);
    _pins->idle();
    auto regs = _buffer2;
    for (auto i = 0; i < 6; ++i)
        regs.oct18(3 + 10 * i, _r[i]);
    cli.println(regs);
    _pins->idle();
}

void RegsPdp11::save() {
    // A trap's frame holds the PS; otherwise MFPS reads it, ahead of the
    // MOVs that set the condition codes; then MMR0 and MMR3.
    SeqPdp11 seq;
    if (!_frame)
        seq.mfps(STORE);
    if (_mmu) {
        seq.movAbsAbs(MmuPdp11::MMR0, STORE);
        seq.movAbsAbs(MmuPdp11::MMR3, STORE);
    }
    for (uint8_t i = 0; i <= InstPdp11::SP; ++i)
        seq.movAbs(i, STORE);
    seq.jmp(_parkedVa);
    uint16_t buf[2 + 8];
    const uint_fast8_t mmu = _mmu ? 2 : 0;
    const uint_fast8_t max = mmu + (_frame ? 7 : 8);
    auto org = _parkedAt;
    _pins->captureWrites(seq.data(), seq.size(), buf, max, org);
    const auto ps = _frame ? 0 : 1;
    _map.mmr0 = mmu ? buf[ps] : 0;
    _map.mmr3 = mmu ? buf[ps + 1] : 0;
    const auto regs = buf + ps + mmu;
    for (auto i = 0; i < 6; ++i)
        _r[i] = regs[i];
    _sp = regs[6];
    if (_frame) {
        // The program's SP is above the frame the debugger's trap pushed.
        _sp += 4;
        _frame = false;
    } else {
        _ps = buf[0] & 0377;  // MFPS writes a byte
    }
    _parkedAt = org;
    if (_map.enabled())
        saveMap();
    if (_fpu)
        saveFpu();
}

// The kernel data space's page address registers.
void RegsPdp11::saveMap() {
    SeqPdp11 seq;
    for (auto i = 0; i < MmuPdp11::PAGES; ++i)
        seq.movAbsAbs(_map.parBase() + 2 * i, STORE);
    seq.jmp(_parkedVa);
    auto org = _parkedAt;
    _pins->captureWrites(
            seq.data(), seq.size(), _map.par, MmuPdp11::PAGES, org);
    _parkedAt = org;
}

// AC4 and AC5 are reached only through AC0, which is stored first. FPS
// goes back on the restore.
void RegsPdp11::saveFpu() {
    auto seq = SeqPdp11().stfps(STORE).setd();
    for (uint8_t ac = 0; ac < 4; ++ac)
        seq.std(ac, STORE);
    for (uint8_t ac = 4; ac < 6; ++ac)
        seq.lddAc0(ac).std(0, STORE);
    seq.jmp(_parkedVa);
    uint16_t buf[1 + 6 * 4];
    auto org = _parkedAt;
    _pins->captureWrites(
            seq.data(), seq.size(), buf, sizeof(buf) / sizeof(buf[0]), org);
    _fps = buf[0];
    _mems->fpMode(_fps & InstPdp11::FPS_FD, _fps & InstPdp11::FPS_FL);
    for (auto ac = 0; ac < 6; ++ac) {
        for (auto i = 0; i < 4; ++i)
            _ac[ac][i] = buf[1 + 4 * ac + i];
    }
    _parkedAt = org;
}

// The debugger answers the loads from STORE: AC4 and AC5 through AC0
// first, then AC0-AC3 and FPS.
void RegsPdp11::restoreFpu() {
    uint16_t data[6 * 4 + 1];
    auto seq = SeqPdp11().setd();
    for (uint8_t i = 0; i < 2; ++i)
        seq.ldd(0, STORE + 8 * i).stdAc0(4 + i);
    for (uint8_t ac = 0; ac < 4; ++ac)
        seq.ldd(ac, STORE + 8 * (2 + ac));
    seq.ldfps(STORE + 8 * 6).jmp(_parkedVa);
    static constexpr uint8_t ORDER[] = {4, 5, 0, 1, 2, 3};
    for (auto k = 0; k < 6; ++k) {
        for (auto i = 0; i < 4; ++i)
            data[4 * k + i] = _ac[ORDER[k]][i];
    }
    data[6 * 4] = _fps;
    auto org = _parkedAt;
    _pins->execInst(seq.data(), seq.size(), org, org, data, bus(STORE),
            sizeof(data) / sizeof(data[0]));
    _parkedAt = org;
}

void RegsPdp11::restore() {
    if (_fpu)
        restoreFpu();
    // RTT pops the PC and PS from below the program's SP, which the
    // debugger answers; it sets the program's priority and T bit together
    // with the jump, and a T bit traps after one instruction. With the
    // memory management on, the program's first fetch ends it wherever it
    // lies.
    const uint16_t sp = _sp - 4;
    SeqPdp11 seq;
    for (uint8_t i = 0; i < 6; ++i)
        seq.movImm(i, _r[i]);
    seq.movImm(InstPdp11::SP, sp).rtt();
    const uint16_t ps = _trace ? (_ps | InstPdp11::PSW_T) : _ps;
    const uint16_t frame[] = {_pc, ps};
    auto org = _parkedAt;
    const uint32_t exit = _map.enabled() ? PinsPdp11::EXIT_END : _pc;
    _pins->execInst(seq.data(), seq.size(), org, exit, frame, bus(sp), 2);
    // A pending interrupt the new priority lets in parks at its handler.
    park(org, org);
}

void RegsPdp11::printAll() const {
    print();
    if (!_fpu)
        return;
    for (auto ac = 0; ac < 6; ++ac) {
        const uint64_t bits = (uint64_t(_ac[ac][0]) << 48) |
                              (uint64_t(_ac[ac][1]) << 32) |
                              (uint32_t(_ac[ac][2]) << 16) | _ac[ac][3];
        libasm::dec_float64_t d;
        d.set(bits);
        char buf[40];
        libasm::StrBuffer str(buf, sizeof(buf));
        str.float64(libasm::float80_t(d));
        cli.print("AC");
        cli.print(char('0' + ac));
        cli.print('=');
        cli.print(buf);
        for (auto w = str.len(); ac % 2 == 0 && w < ac_width; ++w)
            cli.print(' ');
        if (ac % 2) {
            cli.println();
            _pins->idle();
        }
    }
}

void RegsPdp11::helpRegisters() const {
    cli.println("?Reg: R0-R7 SP PC PS");
}

constexpr const char *REGS16[] = {
        "R0",
        "R1",
        "R2",
        "R3",
        "R4",
        "R5",
        "SP",
        "PC",  // 1-8
        "R6",
        "R7",  // 9-10
        "PS",  // 11
};

const Regs::RegList *RegsPdp11::listRegisters(uint_fast8_t n) const {
    static constexpr RegList REG_LIST[] = {
            {REGS16, 11, 1, UINT16_MAX},
    };
    return n < 1 ? &REG_LIST[n] : nullptr;
}

bool RegsPdp11::setRegister(uint_fast8_t reg, uint32_t value) {
    if (reg >= 1 && reg <= 6) {
        _r[reg - 1] = value;
    } else if (reg == 7 || reg == 9) {
        _sp = value;
    } else if (reg == 8 || reg == 10) {
        _pc = value;
        return true;
    } else if (reg == 11) {
        _ps = value;
    }
    return false;
}

}  // namespace pdp11
}  // namespace debugger

// Local Variables:
// mode: c++
// c-basic-offset: 4
// tab-width: 4
// End:
// vim: set ft=cpp et ts=4 sw=4:
