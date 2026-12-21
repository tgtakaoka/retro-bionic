#include "pins_i8048.h"
#include "debugger.h"
#include "devs_i8048.h"
#include "mems_i8048.h"
#include "regs_i8048.h"
#include "seq_i8048.h"
#include "signals_i8048.h"

namespace debugger {
namespace i8048 {

// clang-format off
/**
 * P8048 bus cycle.
 *        |                                                           |
 *        |_   _   _   _   _   _   _   _   _   _   _   _   _   _   _  |_   _
 * XTAL1 _|1|_|2|_|3|_|4|_|5|_|6|_|7|_|8|_|9|_|A|_|B|_|C|_|D|_|E|_|F|_|1|_|2
 *        \ ____________\     \     \                 \             \   \ __
 *   ALE __|             |_____|_____|_________________|_____________|___|
 *       ______________________|     |                 |_____________|______
 * #PSEN                       |_____|_________________|             |
 *       ____________________________|                               |______
 *   #RD                             |_______________________________|
 *       ____________________________|                               |______
 *   #WR                             |_______________________________|
 *                  ________                  ____________
 *   BUS ----------<__addr__>----------------<____inst____>-----------------
 *                  ________                  ______________________
 *   BUS ----------<__addr__>----------------<_________data_________>-------
 */
// clang-format on

namespace {
//      t: min  91 ns; clock period (11 MHz)
//    tLL: min 150 ns; ALE width
//    tAL: min  70 ns; Addr setup to ALE-
//    tLA: min  50 ns; Addr hold from ALE-
//   tCC1: min 480 ns; #RD/#WR width
//   tCC2: min 350 ns; #PSEN width
//    tDW: min 390 ns; Data setup to #WR+
//    tWD: min  40 ns; Data hold from #WR+
//    tDR: min   0 ns, max 110 ns; Data hold from #RD/#PSEN+
//   tRD1: max 375 ns; #RD- to data in
//   tRD2: max 460 ns; #PSEN- to data in
// tLAFC1: min 200 ns; ALE- to #RD/#WR-
// tLAFC2: min  60 ns; ALE- to #PSEN-
//   tCA1: min  25 ns; #RD/#WR+ to ALE+
//   tAC2: min 290 ns; #PSEN+ to ALE+
constexpr auto xtal1_hi_ns = 32;       // 50 ns
constexpr auto xtal1_lo_ns = 32;       // 50 ns
constexpr auto xtal1_hi_ale = 16;      // 50 ns
constexpr auto xtal1_lo_ale = 16;      // 50 ns
constexpr auto xtal1_hi_control = 16;  // 50 ns
constexpr auto xtal1_lo_control = 8;   // 50 ns
constexpr auto xtal1_lo_fetch = 30;    // 50 ns
constexpr auto xtal1_hi_memory = 10;   // 50 ns
constexpr auto xtal1_hi_inject = 20;   // 50 ns
constexpr auto xtal1_lo_input = 14;    // 50 ns
constexpr auto xtal1_lo_read = 10;     // 50 ns
constexpr auto xtal1_lo_write = 1;     // 50 ns
constexpr auto xtal1_hi_write = 20;    // 50 ns
constexpr auto xtal1_hi_capture = 28;  // 50 ns

inline void xtal1_hi() {
    digitalWriteFast(PIN_XTAL1, HIGH);
}

inline void xtal1_lo() {
    digitalWriteFast(PIN_XTAL1, LOW);
}

inline void assert_int() {
    digitalWriteFast(PIN_INT, LOW);
}

inline void negate_int() {
    digitalWriteFast(PIN_INT, HIGH);
}

inline auto signal_ale() {
    return digitalReadFast(PIN_ALE);
}

inline auto signal_psen() {
    return digitalReadFast(PIN_PSEN);
}

inline auto signal_rd() {
    return digitalReadFast(PIN_RD);
}

inline auto signal_wr() {
    return digitalReadFast(PIN_WR);
}

inline auto signal_prog() {
    return digitalReadFast(PIN_PROG);
}

inline auto signal_ss() {
    return digitalReadFast(PIN_SS);
}

inline void assert_ss() {
    digitalWriteFast(PIN_SS, LOW);
}

inline void negate_ss() {
    digitalWriteFast(PIN_SS, HIGH);
}

void negate_reset() {
    digitalWriteFast(PIN_RESET, HIGH);
}

const uint8_t PINS_LOW[] = {
        PIN_RESET,
        PIN_T1,
};

const uint8_t PINS_HIGH[] = {
        PIN_XTAL1,
        PIN_INT,
        PIN_SS,
};

const uint8_t PINS_PULLUP[] = {
        PIN_T0,  // T0 can be output by ENT0 CLK
};

const uint8_t PINS_INPUT[] = {
        PIN_DB0,
        PIN_DB1,
        PIN_DB2,
        PIN_DB3,
        PIN_DB4,
        PIN_DB5,
        PIN_DB6,
        PIN_DB7,
        PIN_ADDR8,
        PIN_ADDR9,
        PIN_ADDR10,
        PIN_ADDR11,
        PIN_ALE,
        PIN_PSEN,
        PIN_RD,
        PIN_WR,
        PIN_PROG,
        PIN_P24,
        PIN_P25,
        PIN_P26,
        PIN_P27,
        PIN_P10,
        PIN_P11,
        PIN_P12,
        PIN_P13,
        PIN_P14,
        PIN_P15,
        PIN_P16,
        PIN_P17,
};

inline void xtal1_cycle_lo() {
    xtal1_hi();
    delayNanoseconds(xtal1_hi_ns);
    xtal1_lo();
}

inline void xtal1_cycle() {
    xtal1_cycle_lo();
    delayNanoseconds(xtal1_lo_ns);
}

}  // namespace

PinsI8048::PinsI8048() {
    auto regs = new RegsI8048(this);
    _regs = regs;
    _devs = new DevsI8048();
    _data = new DataI8048(regs, _devs);
    _mems = new ProgI8048(_data);
}

PinsI8048::~PinsI8048() {
    delete _data;
}

void PinsI8048::checkSoftwareType() {
    // Only the OKI parts have DEC @R0: through R0=1 it clears R1, which
    // MOVX then puts on the bus.
    static constexpr auto DETECT_MSM = SeqI8048()
                                               .movA(1)
                                               .movRA(0)
                                               .movRA(1)
                                               .decAtR0()
                                               .nop()
                                               .movAR(1)
                                               .movxAtR0A();
    uint8_t r1;
    _inst.setSoftwareType(SW_MSM80C48);
    captureWrites(
            DETECT_MSM.data(), DETECT_MSM.size(), nullptr, &r1, sizeof(r1));
    _type = r1 ? SW_I8048 : SW_MSM80C48;
    _inst.setSoftwareType(_type);
    _regs->restore();
}

void PinsI8048::resetPins() {
    // Assert reset condition
    pinsMode(PINS_LOW, sizeof(PINS_LOW), OUTPUT, LOW);
    pinsMode(PINS_HIGH, sizeof(PINS_HIGH), OUTPUT, HIGH);
    pinsMode(PINS_PULLUP, sizeof(PINS_PULLUP), INPUT_PULLUP);
    pinsMode(PINS_INPUT, sizeof(PINS_INPUT), INPUT);

    // Only 5 machine cycles are required if power is already on; give 7
    // of 15 XTAL1 periods each.
    for (auto i = 0; i < 15 * (5 + 2); ++i)
        xtal1_cycle();
    negate_reset();
    while (signal_ale() != LOW)
        xtal1_cycle();
    Cycles::reset();
    // save() leaves #SS=L, holding the CPU in single-step.
    _regs->save();
    checkSoftwareType();
}

Signals *PinsI8048::prepareCycle() {
    auto s = Signals::put();
#ifdef PROFILE_CYCLES
    s->markFetch(0);
    s->idles() = 0;
#endif
    // tC~t1
    while (signal_ale() == LOW)
        xtal1_cycle();
    while (true) {
        // ALE=H
        // t2~t5
        for (auto t = 2;; ++t) {
            xtal1_hi();
            s->getAddress();
            delayNanoseconds(xtal1_hi_ale);
            xtal1_lo();
            delayNanoseconds(xtal1_lo_ale);
            if (signal_ale() == LOW)
                break;
            // ALE still high past t5 under #SS=L: stopped in single-step.
            if (t >= 5 && signal_ss() == LOW) {
                s->markInvalid();
                return s;
            }
        }
        // ALE=L
        // t6~t8
        while (true) {
            xtal1_hi();
            delayNanoseconds(xtal1_hi_control);
            if (s->getControl()) {  // #RD/#WR
                return s;
            }
            xtal1_lo();
            delayNanoseconds(xtal1_lo_control);
            if (signal_ale() != LOW)
                break;                           // found next cycle
            const auto valid = s->getControl();  // #PSEN
            if (valid) {
                // t7
                xtal1_hi();
                delayNanoseconds(xtal1_hi_control);
                return s;
            }
        }
#ifdef PROFILE_CYCLES
        ++s->idles();
#endif
    }
}

Signals *PinsI8048::completeCycle(Signals *s) {
    xtal1_lo();
    if (s->fetch()) {  // program read
        delayNanoseconds(xtal1_lo_fetch);
        // t8
        xtal1_hi();
        if (s->readMemory()) {
            s->data = _mems->read_byte(s->addr);
            delayNanoseconds(xtal1_hi_memory);
        } else {
            delayNanoseconds(xtal1_hi_inject);
        }
        xtal1_lo();
        delayNanoseconds(xtal1_lo_ns);
        // t9
        xtal1_cycle_lo();
        s->outData();
        // tA~tC
        xtal1_cycle();
        xtal1_cycle();
        xtal1_cycle();
        // tD
        xtal1_cycle_lo();
        Signals::inputMode();
        delayNanoseconds(xtal1_lo_input);
        // tE~tF
        xtal1_cycle();
        xtal1_cycle_lo();
    } else if (s->read()) {  // external data read
        delayNanoseconds(xtal1_lo_read);
        // t9
        xtal1_hi();
        if (s->readMemory()) {
            s->data = _data->read(s->addr);
        } else {
            delayNanoseconds(xtal1_hi_inject);
        }
        xtal1_lo();
        delayNanoseconds(xtal1_lo_ns);
        // tA~tB
        xtal1_cycle();
        xtal1_cycle_lo();
        s->outData();
        // tC~tF
        xtal1_cycle();
        xtal1_cycle();
        xtal1_cycle();
        xtal1_cycle_lo();
        // Ensure tDR, but bounded: FLTT floats #RD, which may then stay low.
        for (auto n = 0; n < 1000 && signal_rd() == LOW; ++n)
            ;
        Signals::inputMode();
    } else if (s->write()) {  // external data write
        delayNanoseconds(xtal1_lo_write);
        // t9
        xtal1_cycle();
        // tA
        xtal1_hi();
        delayNanoseconds(xtal1_hi_write);
        s->getData();
        xtal1_lo();
        if (s->writeMemory()) {
            _data->write(s->addr, s->data);
        } else {
            delayNanoseconds(xtal1_hi_capture);
        }
        // tB~tF
        xtal1_cycle();
        xtal1_cycle();
        xtal1_cycle();
        xtal1_cycle();
        xtal1_cycle_lo();
    } else if (s->port()) {
        xtal1_lo();
        delayNanoseconds(xtal1_lo_ns);
        // t7~tF; PROG rises within the machine cycle, unless FLTT floats it.
        for (auto n = 0; n < 2 * 15 && signal_prog() == LOW; ++n) {
            xtal1_cycle();
        }
    }
    Cycles::next();
    return s;
}

Signals *PinsI8048::inject(uint8_t data) {
    return completeCycle(prepareCycle()->inject(data));
}

Signals *PinsI8048::cycle(uint8_t data) {
    negate_ss();
    auto s = inject(data);
    assert_ss();
    return s;
}

void PinsI8048::execInst(const uint8_t *inst, uint8_t len) {
    execute(inst, len, nullptr, nullptr, 0);
}

uint8_t PinsI8048::captureWrites(const uint8_t *inst, uint8_t len,
        uint16_t *addr, uint8_t *buf, uint8_t max) {
    return execute(inst, len, addr, buf, max);
}

uint8_t PinsI8048::execute(const uint8_t *inst, uint8_t len, uint16_t *addr,
        uint8_t *buf, uint8_t max) {
    negate_ss();
    uint8_t inj = 0;
    uint8_t cap = 0;
    while (inj < len || cap < max) {
        auto s = prepareCycle();
        if (inj == 0 && addr)
            *addr = s->addr;
        if (inj < len)
            s->inject(inst[inj]);
        if (cap < max)
            s->capture();
        completeCycle(s);
        if (s->fetch() || s->read())
            ++inj;
        if (s->write()) {
            if (cap < max && buf)
                buf[cap++] = s->data;
        }
    }
    assert_ss();
    return cap;
}

void PinsI8048::idle() {
    // #SS=L holds the CPU in single-step.
    xtal1_cycle();
}

#ifdef PROFILE_CYCLES
// For scripts/record-cycles.py: stop at the HALT ending the pattern and give
// up well before the ring wraps; the debug pin frames the run, to trigger a
// capture on.
void PinsI8048::loop() {
    constexpr auto MAX_CYCLES = 96;
    assert_debug();
    while (true) {
        _devs->loop();
        if (!rawStep())
            return;
        const auto full = Cycles::cycles() >= MAX_CYCLES;
        if (full || haltSwitch()) {
            negate_debug();
            cli.println(full ? "?cycles" : "?halt");
            return;
        }
    }
}
#else
void PinsI8048::loop() {
    while (true) {
        const auto serviced = _devs->loop();
        if (!rawStep() || (serviced && haltSwitch())) {
            return;
        }
    }
}
#endif

void PinsI8048::run() {
    _regs->restore();
    Cycles::reset();
    saveBreakInsts();
    startRunTimer();
    loop();
    stopRunTimer();
    assert_ss();
    restoreBreakInsts();
    disassembleCycles();
    _regs->save();
}

void PinsI8048::injectJumpHere(Signals *s) {
    // JMP takes A11 from MBF; if it lands in the other bank, select the
    // halt's bank, jump again, and restore MBF.
    const auto offset = InstI8048::offset(s->addr - 1);
    s->inject(InstI8048::JMP(offset));
    completeCycle(s);
    inject(lo(offset));
    auto j = prepareCycle();
    const auto mb = InstI8048::mb(j->addr);
    if (mb == InstI8048::mb(s->addr)) {
        j->inject(InstI8048::NOP);
        completeCycle(j);
    } else {
        j->inject(InstI8048::SEL_MB(InstI8048::mb(s->addr)));
        completeCycle(j);
        inject(InstI8048::JMP(offset));
        inject(lo(offset));
        inject(InstI8048::SEL_MB(mb));
    }
}

bool PinsI8048::rawStep(bool step) {
    negate_ss();
    auto s = prepareCycle();
    const auto inst = _mems->read_byte(s->addr);
    const auto len = _inst.instLength(inst);
    if (inst == InstI8048::HALT || len == 0) {
        // A break or unknown opcode: park the CPU on it and stop.
#ifdef PROFILE_CYCLES
        negate_debug();
        s->markFetch(1);
        injectJumpHere(s);
        // Keep the HALT's fetch, the end of the pattern.
        Cycles::discard(s->next());
#else
        injectJumpHere(s);
        Cycles::discard(s);
#endif
        return false;
    }
    if (step) {
        assert_ss();
        // Run until #SS stops the CPU at the next instruction.
        while (s->valid()) {
            completeCycle(s);
            s = prepareCycle();
        }
        return true;
    }
    const auto cycles = _inst.busCycles(inst);
#ifdef PROFILE_CYCLES
    // Keep every strobe as the chip gave it; the mark is the matcher's.
    s->markFetch(cycles);
    completeCycle(s);
    for (auto i = 1; i < cycles; ++i)
        completeCycle(prepareCycle());
#else
    completeCycle(s);
    // Later cycles are not fetches, even those that strobe #PSEN.
    for (auto i = 1; i < cycles; ++i) {
        completeCycle(prepareCycle())->clearFetch();
    }
#endif
    return true;
}

bool PinsI8048::step(bool show) {
    Cycles::reset();
    _regs->restore();
    if (show)
        Cycles::reset();
    if (rawStep(true)) {
        if (show)
            printCycles();
        _regs->save();
        return true;
    }
    return false;
}

void PinsI8048::assertInt(uint8_t) {
    assert_int();
}

void PinsI8048::negateInt(uint8_t) {
    negate_int();
}

void PinsI8048::setBreakInst(uint32_t addr) const {
    _mems->put_prog(addr, InstI8048::HALT);
}

void PinsI8048::printCycles() {
    const auto g = Signals::get();
    const auto cycles = g->diff(Signals::put());
    for (auto i = 0u; i < cycles; ++i) {
        g->next(i)->print();
        idle();
    }
}

const SignalsImpl *PinsI8048::findBacktraceStart() {
#ifdef PROFILE_CYCLES
    return Cycles::tail();  // fetch() is #PSEN here, not the matcher's
#else
    return backtraceStartByFetchCount<Signals>(_lineLimit);
#endif
}

void PinsI8048::printBacktrace() {
#ifdef PROFILE_CYCLES
    // Every cycle, with the matcher's marks.
    printCycles();
#else
    const auto g = Signals::get();
    const auto cycles = g->diff(Signals::put());
    for (auto i = 0u; i < cycles;) {
        const auto s = g->next(i);
        if (s->fetch()) {
            const auto len = _mems->disassemble(s->addr, 1) - s->addr;
            const auto busCycles = _inst.busCycles(s->data);
            for (auto j = len; j < busCycles; ++j)
                s->next(j)->print();
            i += busCycles;
        } else {
            s->print();
            ++i;
        }
        idle();
    }
#endif
}

}  // namespace i8048
}  // namespace debugger

// Local Variables:
// mode: c++
// c-basic-offset: 4
// tab-width: 4
// End:
// vim: set ft=cpp et ts=4 sw=4:
