#include "regs_z280.h"

#include <string.h>
#include "debugger.h"
#include "inst_z280.h"
#include "mems_z280.h"
#include "pins_z280.h"
#include "seq_z280.h"

namespace debugger {
namespace z280 {
namespace {
// clang-format off
//                              1         2         3         4         5         6         7
//                    0123456789012345678901234567890123456789012345678901234567890123456789
const char line1[] = "PC=xxxx SP=xxxx  BC=xxxx DE=xxxx HL=xxxx A=xx F=SZ1H1VNC  I=xx";
const char line2[] = "IX=xxxx IY=xxxx (BC=xxxx DE=xxxx HL=xxxx A=xx F=SZ1H1VNC) R=xx";
const char line3[] = "       USP=xxxx MSR=xxxx IOP=xx CACHE=xx";
// clang-format on
}  // namespace

RegsZ280::RegsZ280(PinsZ280 *pins, MemsZ280 *mems)
    : _pins(pins), _mems(mems), _buffer1(line1), _buffer2(line2), _buffer3(line3) {}

void RegsZ280::print() const {
    auto main = _buffer1;
    main.hex16(3, _pc);
    main.hex16(11, _sp);
    main.hex16(20, _main.bc());
    main.hex16(28, _main.de());
    main.hex16(36, _main.hl());
    main.hex8(43, _main.a);
    main.bits(48, _main.f, 0x80, main + 48);
    main.hex8(60, _i);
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
    alt.hex8(60, _r);
    cli.println(alt);
    _pins->idle();
    auto other = _buffer3;
    other.hex16(11, _usp);
    other.hex16(20, _msr);
    if (_vector == NMI) {
        // Modes 0-2: the NMI cleared the interrupt enables into the
        // Interrupt Shadow register, which only RETN reads.
        other[22] = other[23] = '?';
    }
    other.hex8(29, _iop);
    // What the program caches: I=instructions, D=data (bits clear).
    other[38] = (_cache & 0x40) ? '_' : 'I';
    other[39] = (_cache & 0x20) ? '_' : 'D';
    cli.println(other);
    _pins->idle();
}

void RegsZ280::exchangeRegs(uint32_t &org) const {
    static constexpr auto EXCHANGE = SeqZ280().exAf().exx();
    _pins->execInst(EXCHANGE.data(), EXCHANGE.size(), org);
}

void RegsZ280::saveRegs(reg &regs, uint32_t &org) const {
    // PUSH is a single 16-bit write, landing as [low, high]. The
    // prefetch reaches the end of the window before the last write
    // lands, so a captured sequence ends in a jump: taken, it flushes
    // the pipeline and fetches the exit again, this time after the
    // writes, which is the read execute() ends on.
    static constexpr auto PUSH_ALL =
            SeqZ280().pushAf().pushBc().pushDe().pushHl().jrNext();
    uint8_t buffer[8];
    _pins->captureWrites(
            PUSH_ALL.data(), PUSH_ALL.size(), buffer, sizeof(buffer), org);
    regs.f = buffer[0];
    regs.a = buffer[1];
    regs.c = buffer[2];
    regs.b = buffer[3];
    regs.e = buffer[4];
    regs.d = buffer[5];
    regs.l = buffer[6];
    regs.h = buffer[7];
}

void RegsZ280::restoreRegs(const reg &regs, uint32_t &org) const {
    // F has no load instruction of its own, so AF has to come back
    // through a real POP. Injection cannot answer that read: it lands
    // at SP, nowhere near the window RESTORE occupies, and only reads
    // inside the window are served from it. So the word goes into
    // memory just below the stack and is popped from there. SP ends
    // up exactly where it started, and restore() sets it for real
    // afterwards regardless.
    const auto scratch = static_cast<uint16_t>(_sp - 2);
    _mems->write_byte(scratch, regs.f);
    _mems->write_byte(scratch + 1, regs.a);
    const auto RESTORE =
            SeqZ280()
                    .ldBc(regs.bc())
                    .ldDe(regs.de())
                    .ldHl(regs.hl())
                    .ldSp(scratch)
                    .popAf()
                    .jrNext();  // exit after the POP, not at its prefetch
    _pins->execInst(RESTORE.data(), RESTORE.size(), org);
}

void RegsZ280::save() {
    // CALL pushes the current PC as one word -- the resume point --
    // and jumps. RST 0 would be a byte shorter but jumps straight back
    // to the origin, where it is served the RST again and pushes for
    // as long as the guard allows; calling an address clear of the
    // window cannot wander back into it. The pushed value is the
    // origin plus the length of the CALL.
    static constexpr auto PUSH_PC = SeqZ280().call(0x8000);
    uint8_t buffer[12];
    // Every sequence runs where the previous one left the CPU parked,
    // starting from the address the last exit captured off the bus.
    const auto parked = parkedAt();
    auto org = parked;
    // With the cache on, a miss fills a whole line, so what an injected
    // sequence does not cover is cached as garbage and the next fetch
    // may hit it. So one sequence: purge, keep HL and BC, read the
    // program's Cache Control and cache nothing from here on.
    static constexpr auto ENTRY = SeqZ280()
                                          .pcache()
                                          .pushHl()  // captured
                                          .pushBc()  // captured
                                          .ldC(SeqZ280::CACHE)
                                          .ldctlHlC()
                                          .pushHl()      // captured
                                          .ldHl(0x0060)  // I=1 D=1
                                          .ldctlCHl()
                                          .jrNext();
    _pins->captureWrites(ENTRY.data(), ENTRY.size(), buffer, 6, org);
    const auto hl = le16(buffer + 0);
    const auto bc = le16(buffer + 2);
    if (!_cacheHeld)  // else it reads the debugger's 60H
        _cache = buffer[4];  // 8 bits; LDCTL leaves H undefined
    _cacheHeld = false;
    const auto addr = _pins->captureWrites(
            PUSH_PC.data(), PUSH_PC.size(), buffer, 2, org, physical(0x8000));
    switch (_vector) {
    case NONE:
        _sp = addr + 2 + 6;  // the three captured pushes moved SP too
        // The pushed PC is logical; the fetch it came from was |parked|.
        // Offset the injected code.
        park(le16(buffer) - PUSH_PC.size() - ENTRY.size(), parked);
        break;
    case RST:
    case NMI:
        _sp = _frameAddr + 2;  // above the pushed PC
        break;
    case NMI3:
        _sp = _frameAddr + 4;  // above the pushed PC and MSR
        break;
    }
    saveRegs(_main, org);
    _main.sethl(hl);  // ENTRY used them
    _main.setbc(bc);
    exchangeRegs(org);
    saveRegs(_alt, org);
    exchangeRegs(org);
    // LDCTL and LD A,I/R have no bus transfer of their own, so the
    // value is read back through a captured LD (HL),A.
    static constexpr auto SAVE_OTHERS =
            SeqZ280()
                    .pushIx()
                    .pushIy()
                    .ldctlHlUsp()
                    .pushHl()
                    .ldC(SeqZ280::MSR)
                    .ldctlHlC()
                    .pushHl()
                    .ldC(SeqZ280::IOP)
                    .ldctlHlC()
                    .pushHl()  // L only, H is undefined
                    .ldAI()
                    .ldAtHlA()  // captured, reads back I
                    .ldAR()
                    .ldAtHlA()  // captured, reads back R
                    .jrNext();
    _pins->captureWrites(SAVE_OTHERS.data(), SAVE_OTHERS.size(), buffer,
            sizeof(buffer), org);
    _ix = le16(buffer + 0);
    _iy = le16(buffer + 2);
    _usp = le16(buffer + 4);
    // In the mode 3 NMI service the MSR read is the handler's; the
    // program's came with the push.
    if (_vector != NMI3)
        _msr = le16(buffer + 6);
    _iop = buffer[8];
    _i = buffer[10];
    _r = buffer[11];
    // Leave the CPU parked back where it was, so that between
    // operations "parked at parkedAt()" holds everywhere -- the
    // invariant the next restore(), step or run resumes from.
    const uint16_t back = parked;  // identity at a vector, and after reset
    const auto JP_BACK = SeqZ280().jp(back);
    _pins->execInst(JP_BACK.data(), JP_BACK.size(), org, parked);
    if (_vector == NONE)
        _parkedAddr = org;
}

void RegsZ280::restore() {
    // Every register here has a load instruction, so none of them
    // needs a faked POP. Following a POP with its payload in the
    // instruction stream, as the Z80 does, relies on injection being a
    // running cursor that every read advances; this target answers by
    // address instead, and a stack read falls outside the window
    // entirely.
    const auto LD_OTHERS = SeqZ280()
                                   .ldctl(SeqZ280::IOP, _iop)
                                   .ldA(_i)
                                   .ldIA()
                                   .ldA(_r)
                                   .ldRA()
                                   .ldHl(_usp)
                                   .ldctlUspHl()
                                   .ldIy(_iy)
                                   .ldIx(_ix);
    auto org = parkedAt();
    _pins->execInst(LD_OTHERS.data(), LD_OTHERS.size(), org);
    exchangeRegs(org);
    restoreRegs(_alt, org);
    exchangeRegs(org);
    restoreRegs(_main, org);
    // The last sequence runs from 8000H: what is fetched after its purge
    // stays cached, so it must not be the handler's line, or the next
    // NMI's fetch never reaches the bus.
    static constexpr auto TO_8000 = SeqZ280().jp(0x8000);
    _pins->execInst(TO_8000.data(), TO_8000.size(), org, physical(0x8000));
    // Return the way the vector was taken: the status the push saved
    // may have been edited, so write it back first.
    uint16_t sp;
    switch (_vector) {
    case NONE:
        sp = _sp;
        break;
    // The frame sits just below _sp, which save() puts above it and an
    // edit of SP moves.
    case RST:
        sp = _sp;  // the return address dropped
        break;
    case NMI:
        sp = _sp - 2;
        _mems->write_byte(physical(sp + 0), lo(_pc));
        _mems->write_byte(physical(sp + 1), hi(_pc));
        break;
    case NMI3:
        sp = _sp - 4;
        _mems->write_byte(physical(sp + 0), lo(_msr));
        _mems->write_byte(physical(sp + 1), hi(_msr));
        _mems->write_byte(physical(sp + 2), lo(_pc));
        _mems->write_byte(physical(sp + 3), hi(_pc));
        break;
    }
    // The program's Cache Control back -- or still nothing for a step --
    // and its MSR, unless RETIL restores it; then BC and HL, which those
    // needed, a purge, SP, and the return. After an NMI in modes 0-2 the
    // enables are RETN's to restore, so none are set here.
    const uint16_t cache = _holdCache ? 0x0060 : _cache;
    _cacheHeld = _holdCache;
    const uint16_t msr = _vector == NMI ? (_msr & 0xFF00) : _msr;
    auto seq = SeqZ280().ldctl(SeqZ280::CACHE, cache);
    if (_vector != NMI3)
        seq.ldctl(SeqZ280::MSR, msr);
    seq.ldBc(_main.bc()).ldHl(_main.hl()).pcache().ldSp(sp);
    switch (_vector) {
    case NONE:
    case RST:
        seq.jp(_pc);
        break;
    case NMI:
        seq.retn();
        break;
    case NMI3:
        seq.retil();
        break;
    }
    _vector = NONE;
    _pins->execInst(seq.data(), seq.size(), org, physicalPc());
    _parkedAddr = org;  // the fetch of the PC, as the bus showed it
}

void RegsZ280::helpRegisters() const {
    cli.println("?Reg: PC SP USP IX IY BC DE HL A F B C D E H L I R IOP MSR EX EXX IC DC");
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
        "R",  // 10
        "IOP",  // 11
};
constexpr const char *REGS16[] = {
        "PC",   // 12
        "SP",   // 13
        "USP",  // 14
        "BC",   // 15
        "DE",   // 16
        "HL",   // 17
        "IX",   // 18
        "IY",   // 19
        "MSR",  // 20
};
constexpr const char *EXCHANGE[] = {
        "EX",   // 21
        "EXX",  // 22
};
constexpr const char *CACHE[] = {
        "IC",  // 23: instruction cache, 1 = on
        "DC",  // 24: data cache, 1 = on
};

const Regs::RegList *RegsZ280::listRegisters(uint_fast8_t n) const {
    static constexpr RegList REG_LIST[] = {
            {REGS8, 11, 1, UINT8_MAX},
            {REGS16, 9, 12, UINT16_MAX},
            {EXCHANGE, 2, 21, 1},
            {CACHE, 2, 23, 1},
    };
    return n < 4 ? &REG_LIST[n] : nullptr;
}

bool RegsZ280::setRegister(uint_fast8_t reg, uint32_t value) {
    switch (reg) {
    case 12:
        setPc(value);
        return true;
    case 13:
        _sp = value;
        break;
    case 14:
        _usp = value;
        break;
    case 15:
        _main.setbc(value);
        break;
    case 16:
        _main.setde(value);
        break;
    case 17:
        _main.sethl(value);
        break;
    case 18:
        _ix = value;
        break;
    case 19:
        _iy = value;
        break;
    case 20:
        _msr = value;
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
    case 10:
        _r = value;
        break;
    case 11:
        _iop = value;
        break;
    case 21:
        swap8(_main.a, _alt.a);
        swap8(_main.f, _alt.f);
        break;
    case 22:
        swap8(_main.b, _alt.b);
        swap8(_main.c, _alt.c);
        swap8(_main.d, _alt.d);
        swap8(_main.e, _alt.e);
        swap8(_main.h, _alt.h);
        swap8(_main.l, _alt.l);
        break;
    case 23:  // Cache Control bit I=1 caches no instructions
        _cache = value ? (_cache & ~0x40) : (_cache | 0x40);
        break;
    case 24:  // bit D=1 caches no data
        _cache = value ? (_cache & ~0x20) : (_cache | 0x20);
        break;
    }
    return false;
}

}  // namespace z280
}  // namespace debugger

// Local Variables:
// mode: c++
// c-basic-offset: 4
// tab-width: 4
// End:
// vim: set ft=cpp et ts=4 sw=4:
