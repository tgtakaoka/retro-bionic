#include "pins_mc68hc08az0.h"
#include "debugger.h"
#include "devs_mc6805.h"
#include "inst_mc68hc08.h"
#include "mems_mc6805.h"
#include "regs_mc68hc08.h"

namespace debugger {
namespace mc68hc08az0 {

using mc68hc08::InstMc68HC08;
using mc6805::DevsMc6805;
using mc6805::MemsMc6805;
using mc6805::RegsMc6805;

/**
 * MC68HC08AZ0 bus cycle, four OSC1 periods (bus clock = OSC1/4), with
 * internal read visibility (EBIC IRV) on and no wait states (EBICS 0):
 *
 *       |-----------bus cycle-----------|---
 *      _    __    __    __    __    __    __
 * OSC1  |__|  |__|  |__|  |__|  |__|  |__|
 *      __________             ______________
 *  REB           |___________|              (or WEB)
 *      ____ ________________________ _______
 *    A ____X________________________X_______
 *                        ____              read: data setup 16 ns before
 *    D ---------------<_____>-------       REB+, hold 0; write: valid
 *                                          62 ns after WEB+
 *
 * The debugger runs OSC1 and looks at the strobes between its periods, so
 * it follows wait states and the silence of reset, WAIT and STOP, and of
 * internal cycles before IRV is on.
 *   external read: data out at the strobe, released once REB is high.
 *   internal read: the chip drives the data while REB is low (IRV).
 *   write: data latched once WEB is high, inside its 62 ns hold.
 */

namespace {

//   fBUS: max 8.4 MHz; OSC1/4, so OSC1 at most 33.6 MHz
constexpr auto osc1_hi_ns = 10;  // the rest is digitalWriteFast and the loop
constexpr auto osc1_lo_ns = 6;   // to the strobe sample
//   tdsr: min 16 ns; read data setup to REB+
constexpr auto read_setup_ns = 16;

// OSC1 periods from the last strobe to the next before the CPU counts as
// asleep; a bus cycle is 4.
constexpr uint_fast16_t SLEEP_PERIODS = 32;
// OSC1 periods a strobe may last; CS1 has 3 wait states out of reset.
constexpr uint_fast16_t STROBE_PERIODS = 64;
// STOP recovery is 4096 OSC1 periods, then the interrupt's latency,
// before its pushes.
constexpr uint_fast16_t WAKE_PERIODS = 4 * 4096;
// Bus cycles before the pushes of an interrupt that wakes the CPU.
constexpr uint_fast16_t STOP_CYCLES = 4096 + 64;

inline void osc1_hi() {
    digitalWriteFast(PIN_OSC1, HIGH);
}

inline void osc1_lo() {
    digitalWriteFast(PIN_OSC1, LOW);
}

// One OSC1 period, ending low.
inline void osc1Cycle() {
    osc1_hi();
    delayNanoseconds(osc1_hi_ns);
    osc1_lo();
    delayNanoseconds(osc1_lo_ns);
}

inline bool strobe(uint8_t cntl) {
    return (busRead(CNTL) & cntl) == 0;
}

void negate_reset() {
    pinMode(PIN_RST, INPUT_PULLUP);
    digitalWriteFast(PIN_RST, HIGH);
}

auto reset_asserted() {
    return digitalReadFast(PIN_RST) == LOW;
}

constexpr uint8_t PINS_OPENDRAIN[] = {
        PIN_RST,  // bi-directional
};

constexpr uint8_t PINS_LOW[] = {
        PIN_OSC1,
};

constexpr uint8_t PINS_HIGH[] = {
        PIN_IRQ,
};

constexpr uint8_t PINS_INPUT[] = {
        PIN_ED0,
        PIN_ED1,
        PIN_ED2,
        PIN_ED3,
        PIN_ED4,
        PIN_ED5,
        PIN_ED6,
        PIN_ED7,
        PIN_EA0,
        PIN_EA1,
        PIN_EA2,
        PIN_EA3,
        PIN_EA4,
        PIN_EA5,
        PIN_EA6,
        PIN_EA7,
        PIN_EA8,
        PIN_EA9,
        PIN_EA10,
        PIN_EA11,
        PIN_EA12,
        PIN_EA13,
        PIN_EA14,
        PIN_EA15,
        PIN_REB,
        PIN_WEB,
        PIN_MCLK,
};

}  // namespace

PinsMc68HC08AZ0::PinsMc68HC08AZ0()
    : _addr(0), _resetSeen(false), _irqHeld(false) {
    auto regs = new mc68hc08::RegsMc68HC08(this);
    _regs = regs;
    _devs = new DevsMc6805(ACIA_BASE);
    _mems = new MemsMc6805(this, regs, _devs, 16);
    _inst = new InstMc68HC08();
}

void PinsMc68HC08AZ0::resetCpu() {
    pinsMode(PINS_OPENDRAIN, sizeof(PINS_OPENDRAIN), OUTPUT_OPENDRAIN, LOW);
    pinsMode(PINS_LOW, sizeof(PINS_LOW), OUTPUT, LOW);
    pinsMode(PINS_HIGH, sizeof(PINS_HIGH), OUTPUT, HIGH);
    pinsMode(PINS_INPUT, sizeof(PINS_INPUT), INPUT);
    // RST low for 10 bus cycles.
    for (uint_fast8_t i = 0; i < 4 * 10; ++i)
        osc1Cycle();
    negate_reset();
    // The chip holds RST low through its own reset sequence.
    while (reset_asserted())
        osc1Cycle();
    Cycles::reset();
    prepareCycle();  // the reset vector, on the external bus
    // Fetch the first opcode from 1000, then set up the bus (RegsMc68HC08).
    _regs->reset();
}

Signals *PinsMc68HC08AZ0::currCycle(uint16_t pc) const {
    auto s = SignalsMc68HC08AZ0::put();
    s->getStrobe();
    s->addr = pc ? pc : _addr;
    return s;
}

// The next bus cycle, held at its strobe, or nullptr after |limit| OSC1
// periods without one. An internal reset (COP, illegal opcode or address)
// pulls RST low in the silence before its vector read.
Signals *PinsMc68HC08AZ0::prepareCycle(uint_fast16_t limit) {
    auto s = SignalsMc68HC08AZ0::put();
    for (uint_fast16_t n = 0; n < limit; ++n) {
        if (s->getStrobe()) {
            s->getAddr();
            _addr = s->addr;
            return s;
        }
        if (n >= 4 && reset_asserted())
            _resetSeen = true;
        osc1Cycle();
    }
    return nullptr;
}

// The next bus cycle, which the CPU makes when it isn't asleep; the
// watchdog ends a wait for one that never comes.
Signals *PinsMc68HC08AZ0::prepareCycle() {
    auto s = SignalsMc68HC08AZ0::put();
    while (!s->getStrobe())
        osc1Cycle();
    s->getAddr();
    _addr = s->addr;
    return s;
}

void PinsMc68HC08AZ0::completeCycle(Signals *signals) {
    auto s = static_cast<SignalsMc68HC08AZ0 *>(signals);
    if (s->write()) {
        for (uint_fast16_t n = 0; n < STROBE_PERIODS && strobe(CNTL_WEB); ++n)
            osc1Cycle();
        s->getData();
        if (s->writeMemory())
            mems<MemsMc6805>()->write<DevsMc6805>(s->addr, s->data);
    } else if (is_internal(s->addr)) {
        for (uint_fast16_t n = 0; n < STROBE_PERIODS && strobe(CNTL_REB); ++n) {
            s->getData();
            osc1Cycle();
        }
    } else {
        if (s->readMemory())
            s->data = mems<MemsMc6805>()->read<DevsMc6805>(s->addr);
        s->outData();
        delayNanoseconds(read_setup_ns);
        for (uint_fast16_t n = 0; n < STROBE_PERIODS && strobe(CNTL_REB); ++n)
            osc1Cycle();
        SignalsMc68HC08AZ0::inputMode();
    }
    Cycles::next();
}

// The bytes of |inst| sit at consecutive addresses from the cycle held at
// its strobe: every read of one of those addresses gets its byte, so a
// read ahead or a read again sees what memory would hold. Then |cycles|
// more cycles.
void PinsMc68HC08AZ0::injectReads(const uint8_t *inst, uint_fast8_t len,
        uint_fast8_t cycles, bool discard) {
    constexpr auto inject_cycles = 64;
    auto s = currCycle();
    const auto base = s->addr;
    for (uint_fast8_t fed = 0, n = 0; fed < len; ++n) {
        if (n >= inject_cycles) {
            cli.println("?halt: injection not fetched");
            return;
        }
        const uint16_t off = s->addr - base;
        if (!s->write() && off < len) {
            s->inject(inst[off]);
            if (off >= fed)
                fed = off + 1;
        }
        completeCycle(s);
        if (discard)
            Cycles::discard(s);
        s = prepareCycle();
    }
    for (uint_fast8_t n = 0; n < cycles; ++n) {
        completeCycle(s);
        if (discard)
            Cycles::discard(s);
        s = prepareCycle();
    }
}

bool PinsMc68HC08AZ0::track(Signals *s) {
    const auto cycle = _track.track(s->write(), s->data);
    if (cycle == mc68hc08::TrackMc68HC08::FETCH)
        s->markFetch();
    return cycle != mc68hc08::TrackMc68HC08::LOST;
}

// IRQ is falling-edge triggered (ISCR MODE1 clear). A request still
// asserted, such as one whose vector a halt's save() took in place of
// its SWI, makes no new edge: release it through restore(), and assert
// it again as the run begins.
void PinsMc68HC08AZ0::releaseIrq() {
    _irqHeld = digitalReadFast(PIN_IRQ) == LOW;
    if (_irqHeld)
        negateInt(0);
}

// run() has made the first opcode fetch.
void PinsMc68HC08AZ0::beginRun() {
    auto s = SignalsMc68HC08AZ0::put()->prev();
    s->markFetch();
    _track.begin(s->data);
    _resetSeen = false;
    if (_irqHeld)
        assertInt(0);
}

void PinsMc68HC08AZ0::run() {
    releaseIrq();
    PinsMc6805Base::run();
}

// Makes the cycles of the instruction in progress up to its P, which gets
// an SWI, then the rest of the instruction; DIV, NSA and DAA read that
// opcode again. Holds the SWI's first cycle at its strobe, for
// RegsMc6805::save(). false when the CPU is asleep, the P is internal, or
// the cycles don't follow, each dealt with here.
bool PinsMc68HC08AZ0::stopAt(Signals *s) {
    // An interrupt's pushes can come where the P was due; its own P
    // fetches the handler's first opcode.
    while (s == nullptr || _track.expect() != 'P' || s->write()) {
        if (s == nullptr) {
            disassembleCycles();
            wakeUp();
            return false;
        }
        completeCycle(s);
        if (!track(s)) {
            lostStep(s, "cycles out of step at ");
            return false;
        }
        s = prepareCycle(SLEEP_PERIODS);
    }
    const auto next = s->addr;
    if (is_internal(next)) {
        // Can't inject an instruction for context save
        disassembleCycles();
        resetCpu();
        _regs->setIp(next);
        return false;
    }
    completeCycle(s->inject(mc6805::InstMc6805::SWI));
    track(s);
    while (!_track.atStart()) {
        s = prepareCycle();
        if (!s->write() && s->addr == next)
            s->inject(mc6805::InstMc6805::SWI);
        completeCycle(s);
        track(s);
    }
    prepareCycle();
    return true;
}

// Stops a CPU asleep in WAIT or STOP: both clear the I mask, so an IRQ
// wakes it, and its pushes stand in for save()'s SWI.
void PinsMc68HC08AZ0::wakeUp() {
    // A device may hold IRQ already; leave it as it was.
    const auto held = digitalReadFast(PIN_IRQ) == LOW;
    assertInt(0);
    uint_fast8_t writes = 0;
    for (uint_fast16_t n = 0; writes < 5; ++n) {
        auto s = prepareCycle(WAKE_PERIODS);
        if (s == nullptr || n >= STOP_CYCLES) {
            if (!held)
                negateInt(0);
            cli.println("?halt: CPU didn't wake");
            return;
        }
        completeCycle(s);
        writes = s->write() ? writes + 1 : 0;
    }
    auto s = prepareCycle();  // hi(vector)
    if (!held)
        negateInt(0);
    auto r = regs<RegsMc6805>();
    r->captureContext(s->prev(5));
    r->captureExtra(r->nextIp());
}

void PinsMc68HC08AZ0::lostStep(Signals *s, const char *why) {
    disassembleCycles();
    cli.print("?halt: ");
    cli.print(why);
    cli.printlnHex(s->addr, 4);
    resetCpu();
    _regs->setIp(s->addr);
}

#ifdef PROFILE_CYCLES
// Every bus cycle up to an SWI, for scripts/record-cycles.py. The debug
// pin frames the run, to trigger a capture on.
void PinsMc68HC08AZ0::loop() {
    constexpr auto MAX_CYCLES = 64;
    const auto vec_swi = mems<MemsMc6805>()->vecSwi();
    auto r = regs<RegsMc6805>();
    beginRun();
    assert_debug();
    auto s = prepareCycle(10000);
    for (auto n = 0;; ++n) {
        if (s && s->addr == vec_swi && r->captureContext(s->prev(5))) {
            negate_debug();
            disassembleCycles();
            r->captureExtra(r->nextIp() - 1);  // offset SWI
            return;
        }
        if (s == nullptr || n >= MAX_CYCLES || haltSwitch()) {
            negate_debug();
            disassembleCycles();
            cli.println(s == nullptr ? "?no bus cycle"
                                     : n >= MAX_CYCLES ? "?cycles" : "?halt");
            resetCpu();
            return;
        }
        completeCycle(s);
        track(s);
        s = prepareCycle(10000);
    }
}
#else
// The COP is a mask option here (MORA $1F, COPD clear): a program that
// doesn't service it is reset, and a reset turns off what reset() set up.
void PinsMc68HC08AZ0::loop() {
    const auto vec_swi = mems<MemsMc6805>()->vecSwi();
    beginRun();
    auto s = prepareCycle(SLEEP_PERIODS);
    while (true) {
        const auto serviced = _devs->loop();
        if (s == nullptr) {
            // WAIT or STOP: no bus cycle until an interrupt or a reset.
            if (serviced && haltSwitch()) {
                disassembleCycles();
                wakeUp();
                return;
            }
            s = prepareCycle(SLEEP_PERIODS);
            continue;
        }
        const auto c = _track.expect();
        if (s->addr == InstMc68HC08::RESET_VEC && !s->write() &&
                (_resetSeen || (c != 'r' && c != 'u' && c != 'v'))) {
            // A reset: set the bus up again, then go to its vector.
            _resetSeen = false;
            const auto vec = mems<MemsMc6805>()->resetVector();
            _regs->reset();
            const uint8_t JMP[] = {
                    0xCC, hi(vec), lo(vec),  // JMP vec; ppP
            };
            injectReads(JMP, sizeof(JMP), 0);
            Cycles::reset();
            _track.resync(InstMc68HC08::cycles(JMP[0]), 2);
            s = currCycle();
            continue;
        }
        if (s->addr == vec_swi && !s->write() && checkBreakPoint(s))
            return;
        if (serviced && haltSwitch()) {
            restoreBreakInsts();
            if (stopAt(s)) {
                disassembleCycles();
                _regs->save();
            }
            return;
        }
        completeCycle(s);
        if (!track(s)) {
            if (_track.unknown()) {
                lostStep(s, "unknown opcode at ");
            } else {
                lostStep(s, "cycles out of step at ");
            }
            return;
        }
        s = prepareCycle(SLEEP_PERIODS);
    }
}
#endif

bool PinsMc68HC08AZ0::step(bool show) {
    releaseIrq();
    Cycles::reset();
    _regs->restore();
    if (show)
        Cycles::reset();
    const auto pc = _regs->nextIp();
    if (is_internal(pc))
        return false;
    // Waking the CPU isn't part of a step.
    const auto opc = _mems->get_prog(pc);
    if (!_inst->valid(opc) || opc == InstMc68HC08::WAIT ||
            opc == InstMc68HC08::STOP)
        return false;
    completeCycle(currCycle(pc));
    beginRun();
    if (!stopAt(prepareCycle(SLEEP_PERIODS)))
        return true;
    if (show)
        printCycles();
    _regs->save();
    return true;
}

// The ranges below go to the external bus; the rest is on chip.
bool PinsMc68HC08AZ0::is_internal(uint16_t addr) const {
    if (addr >= 0x0A00 && addr < 0xFE00)
        return false;
    if (addr >= 0xFF00)
        return false;
    if (addr >= 0x0450 && addr < 0x0500)
        return false;
    if (addr >= 0x0580 && addr < 0x0800)
        return false;
    if (addr >= 0xFE10 && addr < 0xFE1C)
        return false;
    return true;
}

}  // namespace mc68hc08az0
}  // namespace debugger

// Local Variables:
// mode: c++
// c-basic-offset: 4
// tab-width: 4
// End:
// vim: set ft=cpp et ts=4 sw=4:
