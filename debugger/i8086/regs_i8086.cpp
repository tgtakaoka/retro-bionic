#include "regs_i8086.h"

#include <str_buffer.h>
#include "debugger.h"
#include "inst_i8086.h"
#include "mems_i8086.h"
#include "pins_i8086_base.h"
#include "seq_i8086.h"

namespace debugger {
namespace i8086 {
namespace {
// clang-format off
//                              1         2         3         4         5
//                    0123456789012345678901234567890123456789012345678901234567890
const char line1[] = "CS:IP=xxxx:xxxx SS:SP=xxxx:xxxx DS=xxxx ES=xxxx F=ODITSZAPC";
const char line2[] = "AX=xxxx BX=xxxx CX=xxxx DX=xxxx SI=xxxx DI=xxxx BP=xxxx";
// clang-format on

// _r and _s indices, as the encodings number them.
enum Reg : uint8_t { AX = 0, CX, DX, BX, SP, BP, SI, DI };
enum Sreg : uint8_t { ES = 0, CS, SS, DS };

// Where the save sequence stores, as offsets in the park's CS; the
// stores are captured, never in memory.
constexpr uint16_t STORE_R = 0x00;
constexpr uint16_t STORE_S = 0x10;
constexpr uint16_t STORE_F = 0x18;
// The 8087's image, past the vectors and the park.
constexpr uint16_t STORE_NPX = 0x0500;
// Plenty of bus cycles for the 8087 to finish an instruction, or to read
// an image in.
constexpr auto npx_tries = 64;
}  // namespace

RegsI8086::RegsI8086(PinsI8086Base *pins)
    : _pins(pins), _buffer1(line1), _buffer2(line2) {}

const char *RegsI8086::cpu() const {
    if (_pins->i80286())
        return "80286";
    if (_pins->i80186())
        return "80186";
    return _pins->vSeries() ? "V30" : "8086";
}

const char *RegsI8086::cpuName() const {
    if (_pins->i80286())
        return "80C286";
    if (_pins->i80186())
        return "80C186";
    if (_pins->vSeries())
        return _pins->bus8() ? "V20" : "V30";
    return _pins->bus8() ? "8088" : "8086";
}

uint32_t RegsI8086::nextIp() const {
    return _pins->physical(_s[CS], _ip);
}

void RegsI8086::setIp(uint32_t addr) {
    _s[CS] = (addr >> 4) & 0xF000;
    _ip = addr;
}

void RegsI8086::parkAt(uint16_t cs, uint16_t ip) {
    _parkCs = _s[CS] = cs;
    _parkIp = _ip = ip;
    _frame = false;
}

void RegsI8086::parkInTrap(
        uint16_t cs, uint16_t ip, uint16_t flags, uint8_t vector,
        uint16_t parkIp) {
    _parkCs = InstI8086::PARK_CS;
    _parkIp = parkIp;
    _s[CS] = cs;
    // INT 3 pushes the address after itself, and so does the NMI that
    // stops a HLT break point in 8080 code; continuing runs the
    // instruction it stood for.
    const auto haltBreak = vector == InstI8086::VEC_NMI && _pins->vSeries() &&
                           (flags & 0x8000) == 0 &&
                           _pins->isBreakPoint(_pins->physical(cs, ip - 1));
    _ip = (vector == InstI8086::VEC_BREAK || haltBreak) ? ip - 1 : ip;
    // The single step's TF is the debugger's.
    _flags = (vector == InstI8086::VEC_STEP) ? (flags & ~InstI8086::FLAGS_TF)
                                             : flags;
    _frame = true;
}

void RegsI8086::print() const {
    auto status = _buffer1;
    status.hex16(6, _s[CS]);
    status.hex16(11, _ip);
    status.hex16(22, _s[SS]);
    status.hex16(27, _r[SP]);
    status.hex16(35, _s[DS]);
    status.hex16(43, _s[ES]);
    status.bits(50, _flags, 0x800, "ODITSZ");
    status.bits(56, _flags, 0x010, "A");
    status.bits(57, _flags, 0x004, "P");
    status.bits(58, _flags, 0x001, "C");
    cli.println(status);
    _pins->idle();
    auto regs = _buffer2;
    regs.hex16(3, _r[AX]);
    regs.hex16(11, _r[BX]);
    regs.hex16(19, _r[CX]);
    regs.hex16(27, _r[DX]);
    regs.hex16(35, _r[SI]);
    regs.hex16(43, _r[DI]);
    regs.hex16(51, _r[BP]);
    cli.println(regs);
    _pins->idle();
    NpxImage npx;
    if (_pins->npx() && readNpx(npx))
        printNpx(npx);
    if (emulation()) {
        // The 8080's registers, as emulation maps them.
        cli.print("8080EMU: A=");
        cli.printHex(lo(_r[AX]), 2);
        cli.print(" BC=");
        cli.printHex(_r[CX], 4);
        cli.print(" DE=");
        cli.printHex(_r[DX], 4);
        cli.print(" HL=");
        cli.printHex(_r[BX], 4);
        cli.print(" SP=");
        cli.printHex(_r[BP], 4);
        cli.print(" PC=");
        cli.printHex(_ip, 4);
        cli.println();
        _pins->idle();
    }
}

void RegsI8086::save() {
    // MOV CS:[disp], reg for each register, then FLAGS through the
    // stack, which the overlay keeps; a far jump back to the park ends
    // it and flushes the queue.
    auto seq = SeqI8086();
    for (uint8_t i = 0; i < 8; ++i)
        seq.movCsReg(STORE_R + 2 * i, i);
    for (uint8_t i = 0; i < 4; ++i)
        seq.movCsSreg(STORE_S + 2 * i, i);
    seq.pushf().popCs(STORE_F).jmpf(_parkCs, _parkIp);

    auto &overlay = _pins->overlay();
    overlay.clear();
    const auto park = _pins->physical(_parkCs, _parkIp);
    auto org = park;
    _pins->execInst(seq.data(), seq.size(), org, park);
    auto stored = [&](uint16_t disp) {
        return overlay.wordAt(_pins->physical(_parkCs, disp));
    };
    for (uint8_t i = 0; i < 8; ++i)
        _r[i] = stored(STORE_R + 2 * i);
    for (uint8_t i = 0; i < 4; ++i) {
        // The program's CS is the frame's, or the park.
        if (i != CS)
            _s[i] = stored(STORE_S + 2 * i);
    }
    if (_frame) {
        // The program's SP is above the frame the debugger's trap pushed.
        _r[SP] += 6;
        _frame = false;
    } else {
        _flags = stored(STORE_F);
    }
}

// A V20/V30's MD flag is 0 in 8080 emulation; the 8086's bit 15 is 1.
bool RegsI8086::emulation() const {
    return _pins->vSeries() && (_flags & 0x8000) == 0;
}

bool RegsI8086::probeVSeries() {
    const auto seq = SeqI8086()
                             .movImm(AX, 0x0101)
                             .aad(16)
                             .movCsReg(STORE_R, AX)
                             .jmpf(_parkCs, _parkIp);
    auto &overlay = _pins->overlay();
    overlay.clear();
    const auto park = _pins->physical(_parkCs, _parkIp);
    auto org = park;
    _pins->execInst(seq.data(), seq.size(), org, park);
    // 1*16+1 on Intel's, 1*10+1 on NEC's.
    return lo(overlay.wordAt(_pins->physical(_parkCs, STORE_R))) == 0x0B;
}

void RegsI8086::execAtPark(const uint8_t *inst, uint_fast8_t len) const {
    auto seq = SeqI8086();
    for (uint_fast8_t i = 0; i < len; ++i)
        seq.put(inst[i]);
    seq.jmpf(_parkCs, _parkIp);
    _pins->overlay().clear();
    const auto park = _pins->physical(_parkCs, _parkIp);
    auto org = park;
    _pins->execInst(seq.data(), seq.size(), org, park);
}

// No FWAIT: an empty socket leaves #TEST to whatever pulls it. The NOPs
// outlast FNSTCW.
bool RegsI8086::probeNpx() {
    NpxImage image;
    _pins->setNpxImage(&image, InstI8086::physical(_parkCs, STORE_NPX));
    static constexpr auto seq = SeqI8086().fnstcwCs(STORE_NPX).nops(8);
    execAtPark(seq.data(), seq.size());
    const auto written = _pins->npxWritten();
    _pins->setNpxImage(nullptr, 0);
    return written == 2;
}

// No FWAIT may wait on the 8087 while it holds an unmasked exception, as
// BUSY stays high until cleared; bus cycles let it finish otherwise. Its
// cycles stay out of the ring, which holds the stopped program's.
bool RegsI8086::readNpx(NpxImage &image) const {
    Cycles::Hold hold;
    static constexpr auto nops = SeqI8086().nops(8);
    for (auto i = 0; i < npx_tries && _pins->npxBusy(); ++i)
        execAtPark(nops.data(), nops.size());
    _pins->setNpxImage(&image, InstI8086::physical(_parkCs, STORE_NPX));
    // FNSAVE initializes the 8087: BUSY falls once the image is out.
    static constexpr auto save = SeqI8086().fnsaveCs(STORE_NPX).wait();
    execAtPark(save.data(), save.size());
    const auto written = _pins->npxWritten();
    _pins->setNpxImage(&image, InstI8086::physical(_parkCs, STORE_NPX));
    static constexpr auto load = SeqI8086().frstorCs(STORE_NPX);
    execAtPark(load.data(), load.size());
    for (auto i = 0; i < npx_tries && _pins->npxRead() < NpxImage::SIZE; ++i)
        execAtPark(nops.data(), nops.size());
    const auto read = _pins->npxRead();
    _pins->setNpxImage(nullptr, 0);
    const auto saved = written == NpxImage::SIZE;
    if (!saved || read < NpxImage::SIZE) {
        cli.print("?NPX: saved ");
        cli.printDec(written);
        cli.print(" loaded ");
        cli.printDec(read);
        cli.println();
    }
    return saved;
}

void RegsI8086::printNpx(const NpxImage &npx) const {
    cli.print("CW=");
    cli.printHex(npx.cw(), 4);
    cli.print(" SW=");
    cli.printHex(npx.sw(), 4);
    cli.print(" TW=");
    cli.printHex(npx.tw(), 4);
    cli.print(" IP=");
    cli.printHex(npx.ip(), 5);
    cli.print(" OP=");
    cli.printHex(npx.op(), 5);
    cli.print(" FOP=");
    cli.printHex(npx.opcode(), 4);
    cli.println();
    _pins->idle();
    auto shown = 0;
    for (uint8_t i = 0; i < 8; ++i) {
        if (npx.empty(i))
            continue;
        char buf[40];
        libasm::StrBuffer str(buf, sizeof(buf));
        str.float80(libasm::float80_t(npx.exp(i), npx.sig(i)));
        if (shown % 2)
            cli.print("  ");
        cli.print("ST");
        cli.print(char('0' + i));
        cli.print('=');
        cli.print(buf);
        if (++shown % 2 == 0) {
            cli.println();
            _pins->idle();
        }
    }
    if (shown % 2)
        cli.println();
}

void RegsI8086::restore(bool step) {
    // The segment and general registers by MOV, SS and SP together (MOV
    // SS holds interrupts off for one instruction), then IRET from a
    // frame the overlay holds below the program's SP.
    const uint16_t sp = _r[SP] - 6;
    const uint16_t flags = step ? (_flags | InstI8086::FLAGS_TF) : _flags;
    auto &overlay = _pins->overlay();
    overlay.clear();
    const uint16_t frame[] = {_ip, _s[CS], flags};
    for (uint8_t i = 0; i < 3; ++i) {
        overlay.put(_pins->physical(_s[SS], sp + 2 * i), lo(frame[i]));
        overlay.put(_pins->physical(_s[SS], sp + 2 * i + 1), hi(frame[i]));
    }
    auto seq = SeqI8086()
                       .movImm(AX, _s[ES])
                       .movSregAx(ES)
                       .movImm(AX, _s[DS])
                       .movSregAx(DS);
    for (uint8_t i = CX; i <= DI; ++i) {
        if (i != SP)
            seq.movImm(i, _r[i]);
    }
    seq.movImm(AX, _s[SS])
            .movSregAx(SS)
            .movImm(SP, sp)
            .movImm(AX, _r[AX])
            .iret();
    auto org = _pins->physical(_parkCs, _parkIp);
    _pins->execInst(seq.data(), seq.size(), org, PinsI8086Base::EXIT_OVERLAY);
}

void RegsI8086::helpRegisters() const {
    cli.println("?Reg: AX BX CX DX SP BP SI DI CS DS SS ES IP F AL-DH");
}

constexpr const char *REGS16[] = {
        "AX",
        "CX",
        "DX",
        "BX",
        "SP",
        "BP",
        "SI",
        "DI",  // 1-8
        "ES",
        "CS",
        "SS",
        "DS",  // 9-12
        "IP",
        "F",  // 13-14
};
constexpr const char *REGS8[] = {
        "AL",
        "CL",
        "DL",
        "BL",
        "AH",
        "CH",
        "DH",
        "BH",  // 15-22
};

const Regs::RegList *RegsI8086::listRegisters(uint_fast8_t n) const {
    static constexpr RegList REG_LIST[] = {
            {REGS16, 14, 1, UINT16_MAX},
            {REGS8, 8, 15, UINT8_MAX},
    };
    return n < 2 ? &REG_LIST[n] : nullptr;
}

bool RegsI8086::setRegister(uint_fast8_t reg, uint32_t value) {
    if (reg >= 1 && reg <= 8) {
        _r[reg - 1] = value;
    } else if (reg >= 9 && reg <= 12) {
        _s[reg - 9] = value;
        return reg == 10;
    } else if (reg == 13) {
        _ip = value;
        return true;
    } else if (reg == 14) {
        _flags = value;
    } else if (reg >= 15 && reg <= 18) {
        auto &r = _r[reg - 15];
        r = uint16(hi(r), value);
    } else if (reg >= 19 && reg <= 22) {
        auto &r = _r[reg - 19];
        r = uint16(value, lo(r));
    }
    return false;
}

}  // namespace i8086
}  // namespace debugger

// Local Variables:
// mode: c++
// c-basic-offset: 4
// tab-width: 4
// End:
// vim: set ft=cpp et ts=4 sw=4:
