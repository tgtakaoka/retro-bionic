#include "pins_z80.h"
#include "debugger.h"
#include "devs_z80.h"
#include "digital_bus.h"
#include "inst_z80.h"
#include "mems_z80.h"
#include "regs_z80.h"
#include "signals_z80.h"

// DIAGNOSTIC: Teensy cycles per phase of a run's bus cycle; remove.
namespace debugger {
namespace z80 {

// clang-format off
/**
 * Z80 bus cycle.
 *          |   T1  |   T2  |   T3  |   T4  |   T1  |   T2  |   T3  |   T1  |   T2  |   T3  |
 *          |___    |___    |___    |___    |___    |___    |___    |___    |___    |___    |___
 *  CLK  ___|   |___|   |___|   |___|   |___|   |___|   |___|   |___|   |___|   |___|   |___|
 *       ___\ __\___________\ __\___________\ __\_______________\____\__\_______\___________\ __
 * ADDR  ____X___|___________X___|___________X___|_______________|___X___|_______|___________X__
 *       ____|   |           |___|___________|___|_______________|_______|_______|___________|__
 *  #M1      |___|___________|   |           |   |               |       |       |           |
 *       ________|           |___|           |___|               |_______|       |           |__
 * #MREQ         |___________|   |___________|   |_______________|       |_______|___________|
 *       ________|___________|               |___|_______________|_______________|___________|__
 * #RFSH         |           |_______________|   |               |               |           |
 *       ________|           |___________________|               |_______________|___________|__
 *  #RD          |___________|                   |_______________|               |           |
 *       ________________________________________________________________________|           |__
 *  #WR                                                                          |___________|
 *                          __                                  __          __________________
 * DATA  ------------------<__>--------------------------------<__>--------<__________________>--
 *
 *          |   T1  |   T2  |   TW  |   TW  |   T3  |   T4  |   T1  |   T2  |   TW  |   T3  |
 *          |___    |___    |___    |___    |___    |___    |___    |___    |___    |___    |___
 *  CLK  ___|   |___|   |___|   |___|   |___|   |___|   |___|   |___|   |___|   |___|   |___|
 *       ___\___________________\___________\ __\___________\_______\___________________\____\__
 * ADDR  ____X___________________|___________X___|___________X_______|___________________|___X__
 *       ____|                   |           |___|___________|_______|___________________|______
 *  #M1      |___________________|___________|   |           |       |                   |
 *       ________________________|___________|___|           |_______|___________________|______
 * #RFSH                         |           |   |___________|       |                   |
 *       ________________________|___________|___|           |_______|___________________|______
 * #MREQ                         |           |   |___________|       |                   |
 *       ________________________|           |_______________________|                   |______
 * #IORQ                         |___________|                       |___________________|
 *       ____________________________________________________________|                   |______
 *  #RD                                                              |___________________|
 *       ____________________________________________________________|                   |______
 *  #WR                                                              |___________________|
 *                                          __                     ____________________ __
 * DATA  ----------------------------------<__>-------------------<____________________<__>-----
 */
// clang-format on

namespace {

//         TcC: min 250 ns; CLK cycle time
//     TdCr(A): max 110 ns; Address valid from CLK+
//   TdCr(M1f): max 100 ns; CLK+ to #M1-
//   TdCr(M1r): max 100 ns; CLK+ to #M1+
// TdCf(MREQf): max  85 ns; CLK- to #MREQ-
// TdCr(MREQr): max  85 ns; CLK+ to #MREQ+
//   TdCf(RDf): max  95 ns; CLK- to #RD-
//   TdCr(RDr): max  95 ns; CLK+ to #RD+
//     TsD(Cr): min  35 ns; Data setup to CLK+
// TdCr(RFSHf): max 130 ns; CLK+ to #RFSH-
//     TwMREQh: min 110 ns; #MREQ pulse width HIGH
// TdCr(RFSHr): max 120 ns; CLK+ to #RFSH+
//   TdCf(WRf): max  80 ns; CLK- to #WR-
//   TdCf(WRr): max  80 ns; CLK- to #WR+
//     TdCf(D): max 150 ns; CLK- to data valid
// TdCf(IORQf): max  85 ns; CLK- to #IORQ-
// TdCf(IORQr): max  85 ns; CLK- to #IORQ+

// CLK runs free from the PWM. #WAIT, asserted except to end a cycle,
// holds the CPU in a wait state from T2 of each memory cycle and TW of each
// I/O cycle; it is sampled on each CLK fall from T2 on. The refresh in T3
// and T4 of an M1 cycle is not held.

constexpr uint32_t clk_hz = 4054054;  // 150 MHz / 37; Z8400A 4 MHz
// NMOS: each CLK half lasts at most 2 us.
constexpr uint32_t clk_min_hz = 250000;
#ifdef TUNE_CLOCK
// K may overclock the CPU.
constexpr auto clk_half_min_ns = 80;
#else
constexpr auto clk_half_min_ns = 110;  // TwCh/TwCl min
#endif
// Teensy cycles in a CLK clock at the slowest rate, so the waits below
// hold at any rate.
constexpr uint32_t clk_max_cycles = F_CPU / clk_min_hz;
// #RESET must be active for at least three clocks.
constexpr auto reset_ns = 5 * (1000000000 / clk_min_hz);
// Waits for a bus cycle last 1000 clocks, far past an instruction's
// internal states.
constexpr auto cycle_cycles = 1000 * clk_max_cycles;
// A strobe follows its request, and ends, within a few clocks.
constexpr auto strobe_cycles = 4 * clk_max_cycles;
// Refreshes prepareCycle() skips before giving up; one follows each
// instruction fetch.
constexpr auto skip_cycles = 16;
// Bus cycles execute() takes before giving up on its injection.
constexpr auto inject_cycles = 256;
// Polls runMemory() makes for a cycle before prepareCycle() takes over.
constexpr uint32_t fast_spins = 4096;

inline void assert_nmi() {
    digitalWriteFast(PIN_NMI, LOW);
}

inline void negate_nmi() {
    digitalWriteFast(PIN_NMI, HIGH);
}

inline void assert_int() {
    digitalWriteFast(PIN_INT, LOW);
}

inline void negate_int() {
    digitalWriteFast(PIN_INT, HIGH);
}

inline auto signal_rd() {
    return digitalReadFast(PIN_RD);
}

inline auto signal_wr() {
    return digitalReadFast(PIN_WR);
}

inline auto signal_m1() {
    return digitalReadFast(PIN_M1);
}

inline auto signal_mreq() {
    return digitalReadFast(PIN_MREQ);
}

inline auto signal_iorq() {
    return digitalReadFast(PIN_IORQ);
}

inline void assert_wait() {
    digitalWriteFast(PIN_WAIT, LOW);
}

inline void negate_wait() {
    digitalWriteFast(PIN_WAIT, HIGH);
}

void negate_reset() {
    digitalWriteFast(PIN_RESET, HIGH);
}

constexpr uint8_t PINS_LOW[] = {
        PIN_RESET,
};

constexpr uint8_t PINS_HIGH[] = {
        PIN_HALT,
        PIN_BUSREQ,
        PIN_WAIT,
        PIN_INT,
        PIN_NMI,
};

constexpr uint8_t PINS_INPUT[] = {
        PIN_D0,
        PIN_D1,
        PIN_D2,
        PIN_D3,
        PIN_D4,
        PIN_D5,
        PIN_D6,
        PIN_D7,
        PIN_AL0,
        PIN_AL1,
        PIN_AL2,
        PIN_AL3,
        PIN_AL4,
        PIN_AL5,
        PIN_AL6,
        PIN_AL7,
        PIN_AM8,
        PIN_AM9,
        PIN_AM10,
        PIN_AM11,
        PIN_AH12,
        PIN_AH13,
        PIN_AH14,
        PIN_AH15,
        PIN_M1,
        PIN_MREQ,
        PIN_IORQ,
        PIN_RD,
        PIN_WR,
        PIN_RFSH,
        PIN_BUSACK,
};

}  // namespace

PinsZ80::PinsZ80() : PinsZ80Base(), _clock(clk_half_min_ns, clk_min_hz) {
    _mems = new MemsZ80Dma();
    _devs = new DevsZ80(USART_BASE, _mems);
    _regs = new RegsZ80(this);
#ifdef TUNE_CLOCK
    _clockInput = clk_hz;
#endif
}

void PinsZ80::resetPins() {
    // #RESET is asserted first: a glitch on CLK is harmless.
    pinsMode(PINS_LOW, sizeof(PINS_LOW), OUTPUT, LOW);
    pinsMode(PINS_HIGH, sizeof(PINS_HIGH), OUTPUT, HIGH);
    pinsMode(PINS_INPUT, sizeof(PINS_INPUT), INPUT);
#ifdef TUNE_CLOCK
    _clock.begin(_clockInput);
#else
    _clock.begin(clk_hz);
#endif
    _clock.start();
    delayNanoseconds(reset_ns);
    negate_reset();
    // #WAIT holds the first fetch.
    assert_wait();
    Cycles::reset();
    prepareWait();
    _regs->setIp(InstZ80::ORG_RESET);
    _regs->save();
}

// Returns the cycle a strobe starts, held by #WAIT; a refresh is skipped.
Signals *PinsZ80::prepareCycle() const {
    const auto s = Signals::put();
    for (auto skip = 0;; ++skip) {
        if (skip >= skip_cycles) {
            // Give up on a request that never moves data.
            cli.println("?halt: no data cycle");
            s->noCycle();
            return s;
        }
        if (!waitUntil(
                    [s] {
                        s->getControl();
                        return !s->nobus();
                    },
                    cycle_cycles)) {
            // Give up rather than wedge the board, leaving the halt switch
            // to stop the run.
            cli.println("?halt: no bus cycle");
            s->noCycle();
            return s;
        }
        // #RD and #WR follow #MREQ and #IORQ; a refresh has neither.
        waitUntil(
                [s] {
                    s->getControl();
                    return s->nobus() || s->strobe();
                },
                strobe_cycles);
        if (s->strobe()) {
            s->getAddress();
            return s;
        }
        waitUntil(
                [s] {
                    s->getControl();
                    return s->nobus();
                },
                strobe_cycles);
    }
}

Signals *PinsZ80::completeCycle(Signals *s) const {
    if (s->nobus())
        return s;
    if (s->mreq()) {  // Memory read or write cycles
        if (s->read()) {
            if (s->readMemory())
                s->data = _mems->read(s->addr);
            s->outData();
        } else {
            s->getData();
            if (s->writeMemory())
                _mems->write(s->addr, s->data);
        }
    } else {  // Input or output cycles
        const uint8_t ioaddr = s->addr;
        if (s->read()) {
            if (_devs->isSelected(ioaddr))
                s->data = _devs->read(ioaddr);
            s->outData();
        } else if (s->intack()) {  // Interrupt acknowledge cycle
            s->markRead();
            s->data = _devs->vector();
            s->outData();
        } else {
            s->getData();
            if (_devs->isSelected(ioaddr))
                _devs->write(ioaddr, s->data);
        }
    }
    // An interrupt here would leave #WAIT negated into the next cycle,
    // which then ends unserved.
    noInterrupts();
    // assert_debug();
    negate_wait();
    // #MREQ stays low into a refresh; the strobe ends the cycle. The
    // books wait until then, not to delay the release.
    waitUntil(
            [] {
                const auto c = busRead(CNTL);
                return (c & (CNTL_RD | CNTL_WR)) == (CNTL_RD | CNTL_WR) &&
                       (c & (CNTL_M1 | CNTL_IORQ)) != 0;
            },
            strobe_cycles);
    assert_wait();
    // negate_debug();
    interrupts();
    Cycles::next();
    s->inputMode();
    return s;
}

// The CPU comes to its next cycle by itself and waits there.
Signals *PinsZ80::prepareWait() const {
    return prepareCycle();
}

Signals *PinsZ80::resumeCycle(uint16_t pc) const {
    const auto s = Signals::put();
    waitUntil(
            [s] {
                s->getControl();
                return s->strobe();
            },
            cycle_cycles);
    s->setAddress(pc);
    return completeCycle(s);
}

Signals *PinsZ80::inject(uint8_t data) const {
    return completeCycle(prepareCycle()->inject(data));
}

uint16_t PinsZ80::execute(
        const uint8_t *inst, uint_fast8_t len, uint8_t *buf, uint_fast8_t max) {
    uint16_t addr = 0;
    uint8_t inj = 0;
    uint8_t cap = 0;
    auto s = Signals::put();
    for (auto n = 0;; ++n) {
        if (n >= inject_cycles) {
            cli.println("?halt: injection stalled");
            prepareWait();
            return addr;
        }
        if (inj < len)
            s->inject(inst[inj]);
        if (cap < max)
            s->capture();
        if (inj == 0) {
            resumeCycle(_regs->nextIp());
        } else {
            completeCycle(s);
        }
        if (s->mreq()) {
            if (s->read()) {
                if (inj < len)
                    ++inj;
            } else {
                if (cap == 0)
                    addr = s->addr;
                if (cap < max && buf)
                    buf[cap++] = s->data;
            }
        }
        if (inj >= len && cap >= max) {
            prepareWait();
            return addr;
        }
        s = prepareCycle();
    }
}

bool PinsZ80::isRst38Break(const Signals *org_rst) const {
    // The RST 38H fetch, its two pushes, then this vector fetch.
    const auto rst38h = org_rst->prev(3);
    if (rst38h->data == InstZ80::RST38H) {
        if (org_rst->prev(1)->mwrite() && org_rst->prev(2)->mwrite()) {
            if (isBreakPoint(rst38h->addr))
                return true;  // break point
            if (_mems->read(InstZ80::ORG_RST38H) == InstZ80::RST38H)
                return true;  // halt to system
        }
    }
    return false;
}

// Serves plain memory cycles until one that needs completeCycle(): I/O, an
// interrupt acknowledge, a fetch of 0038H, or no cycle at all. The CPU
// samples #WAIT about 130 ns after #RD falls; released by then, with the
// data out, a cycle has no wait state.
bool PinsZ80::runMemory() const {
    const auto mem = mems<MemsZ80Dma>()->bytes();
    while (true) {
        const auto s = Signals::put();
        uint32_t c;
        auto spins = fast_spins;
        while (true) {
            c = busRead(CNTL);
            if ((c & CNTL_RD) == 0)
                break;
            if ((c & CNTL_IORQ) == 0 || --spins == 0)
                return true;
            if ((c & CNTL_MREQ) == 0) {
                // #RD may follow #MREQ by a few ns. #RFSH is read first: an
                // interrupt in between may end the refresh, and the cycle
                // then held is not one.
                const auto refresh = digitalReadFast(PIN_RFSH) == LOW;
                c = busRead(CNTL);
                if ((c & CNTL_RD) == 0 || (!refresh && (c & CNTL_MREQ) == 0))
                    break;
            }
        }
        if (c & CNTL_MREQ)
            return true;
        const uint32_t lo = PIN(AL);
        const uint32_t hi = PIN(AM);
        const uint16_t addr =
                busValue(AL, lo) | busValue(AM, hi) | busValue(AH, hi);
        if (c & CNTL_RD) {
            // Released before #WR falls, half a clock after #WAIT's sample.
            noInterrupts();
            negate_wait();
            waitUntil([] { return signal_wr() == LOW; }, strobe_cycles);
            s->setCycle(addr, c);
            s->getData();
            mem[addr] = s->data;
            waitUntil(
                    [] {
                        constexpr auto ended = CNTL_WR | CNTL_MREQ;
                        return (busRead(CNTL) & ended) == ended;
                    },
                    strobe_cycles);
            assert_wait();
            interrupts();
            Cycles::next();
            continue;
        }
        if (addr == InstZ80::ORG_RST38H && (c & CNTL_M1) == 0)
            return true;
        const uint8_t data = mem[addr];
        busWrite(D, data);
        busMode(D, OUTPUT);
        // An interrupt here would leave #WAIT negated into the next cycle.
        noInterrupts();
        negate_wait();
        s->setCycle(addr, c);
        s->data = data;
        waitUntil([] { return signal_rd() != LOW; }, strobe_cycles);
        s->inputMode();
        assert_wait();
        interrupts();
        Cycles::next();
        // The refresh leaves time to spare after a fetch.
        if ((c & CNTL_M1) == 0 && _devs->loop() && haltSwitch())
            return false;
    }
}

bool PinsZ80::loop() {
    resumeCycle(_regs->nextIp());
    while (true) {
        if (!runMemory())
            return suspend();
        const auto s = prepareCycle();
        if (s->addr == InstZ80::ORG_RST38H && s->fetch()) {
            if (isRst38Break(s)) {
                const auto rst38h = s->prev(3);
                // restore PC to the break point
                completeCycle(s->inject(InstZ80::RET));
                inject(lo(rst38h->addr));
                inject(hi(rst38h->addr));
                Cycles::discard(rst38h);
                prepareWait();
                return true;
            }
        }
        completeCycle(s);
        if (_devs->loop() && haltSwitch())
            return suspend();
    }
}

void PinsZ80::run() {
    _regs->restore();
    Cycles::reset();
    saveBreakInsts();
    startRunTimer();
    const auto stopped = loop();
    stopRunTimer();
    restoreBreakInsts();
    disassembleCycles();
    // A failed halt never got the NMI acknowledge, so there is no saved
    // context: keep the registers from the last good save.
    if (stopped)
        _regs->save();
}

// Bus cycles to wait for the NMI acknowledge; an instruction takes far fewer.
constexpr auto nmi_ack_cycles = 1024;

bool PinsZ80::suspend() {
    assert_nmi();
    // Bound the wait; loop() polls the halt switch only between steps.
    for (auto n = 0; n < nmi_ack_cycles; ++n) {
        const auto s = prepareCycle();
        if (s->fetch() && s->addr == InstZ80::ORG_NMI) {
            negate_nmi();
            // RET, not RETN, keeps IFF1 clear through the save
            completeCycle(s->inject(InstZ80::RET));
            // Feed RET the PC the NMI pushed, low byte first.
            inject(s->prev()->data);
            inject(s->prev(2)->data);
            // Drop the NMI's dummy opcode fetch and both pushes.
            Cycles::discard(s->prev(3));
            prepareWait();
            return true;
        }
        completeCycle(s);
    }
    negate_nmi();
    prepareWait();
    cli.println("?halt: no NMI acknowledge");
    return false;
}

bool PinsZ80::rawStep() {
    const auto pc = _regs->nextIp();
    if (_mems->read_byte(pc) == InstZ80::HALT)
        return false;
    assert_nmi();
    resumeCycle(pc);
    return suspend();
}

bool PinsZ80::step(bool show) {
    Cycles::reset();
    _regs->restore();
    if (show)
        Cycles::reset();
    if (rawStep()) {
        if (show)
            printCycles();
        _regs->save();
        return true;
    }
    return false;
}

void PinsZ80::assertInt(uint8_t) {
    assert_int();
}

void PinsZ80::negateInt(uint8_t) {
    negate_int();
}

void PinsZ80::printCycles() {
    const auto g = Signals::get();
    const auto cycles = g->diff(Signals::put());
    for (auto i = 0u; i < cycles; ++i) {
        g->next(i)->print();
        idle();
    }
}

const SignalsImpl *PinsZ80::findBacktraceStart() {
    return backtraceStartByFetchCount<Signals>(_lineLimit);
}

void PinsZ80::printBacktrace() {
    const auto g = Signals::get();
    const auto cycles = g->diff(Signals::put());
    for (auto i = 0u; i < cycles;) {
        const auto s = g->next(i);
        if (s->fetch()) {
            const auto next = _mems->disassemble(s->addr, 1);
            i += next - s->addr;
        } else {
            s->print();
            ++i;
        }
        idle();
    }
}

}  // namespace z80
}  // namespace debugger

// Local Variables:
// mode: c++
// c-basic-offset: 4
// tab-width: 4
// End:
// vim: set ft=cpp et ts=4 sw=4:
