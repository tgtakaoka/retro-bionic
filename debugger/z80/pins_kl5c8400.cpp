#include "pins_kl5c8400.h"
#include "debugger.h"
#include "devs_z80.h"
#include "digital_bus.h"
#include "inst_z80.h"
#include "mems_z80.h"
#include "regs_z80.h"
#include "signals_kl5c8400.h"

namespace debugger {
namespace kl5c8400 {

using z80::InstZ80;
using z80::MemsZ80Dma;
using z80::RegsZ80;
using z80::waitUntil;

// clang-format off
/**
 * KL5C8400 bus cycles in KC80 mode (CNFG low), memory with 1 wait.
 *           |  T1   |  T2   |  Tw   |  T3   |  T1   |
 *            ___     ___     ___     ___     ___
 *  CLK  ____|   |___|   |___|   |___|   |___|   |___|
 *       ____ ______________________________ ________
 * ADDR  ____X______________________________X________
 *       __________                     ___________
 * #MRD            \___________________/           \__
 *       ______________                 _______________
 * #MWR                \_______________/
 *       ______________                 _______________
 *  #M1                \_______________/  (high in an opcode fetch)
 *                            _________________
 * #WAIT ____________________/                 \_______
 *
 * #MRD falls in T1 low, #MWR, #IORD and #IOWR just after T2 rises. An I/O
 * cycle has a clock more, and #M1 falls in its T3. The CPU latches read
 * data at the last falling edge, and the strobe rises after it. #WAIT is
 * sampled as the last T rises, or a Tw in its place.
 */
// clang-format on

namespace {

// CLK runs free from the PWM, and #WAIT, low except to end a cycle, holds
// the CPU in each bus cycle. The data sheet rates the clock 0-33 MHz but
// gives no AC timing; strobes and #M1 follow a clock edge by 8-16 ns
// (measured).

// 150 MHz / 6. At 30 MHz a run fails.
constexpr uint32_t clk_hz = 25000000;
constexpr uint32_t clk_max_hz = 33000000;
constexpr uint32_t clk_min_hz = 2000000;
constexpr auto clk_half_min_ns = 13;
// RESET_ must stay low for at least three clocks.
constexpr auto reset_ns = 5 * (1000000000 / clk_min_hz);
// Clocks to wait for a bus cycle, far past an instruction's internal states.
constexpr auto cycle_clocks = 1000;
// Clocks a strobe lasts at most: four for an I/O cycle.
constexpr auto strobe_clocks = 8;
// Bus cycles execute() takes before giving up on its injection.
constexpr auto inject_cycles = 256;

// #M1 falls after T2 rises, half a clock past #MRD, by its lag.
constexpr uint32_t m1_lag_cycles = F_CPU / 1000000 * 20 / 1000;
// A #WAIT pulse spans one rising edge with its setup and hold.
constexpr uint32_t pulse_margin_cycles = F_CPU / 1000000 * 10 / 1000;
// Clocks with no strobe before an interrupt acknowledge, #M1 low, is let
// go; and any other held cycle, past the longest internal states.
constexpr auto intack_clocks = 8;
constexpr auto held_clocks = 64;
// Looks for a strobe before runMemory() gives up, past most internal states.
constexpr auto fast_spins = 32;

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
        PIN_CNFG,  // KC80 mode
        PIN_WAIT,
};

constexpr uint8_t PINS_HIGH[] = {
        PIN_BUSREQ,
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
        PIN_MRD,
        PIN_MWR,
        PIN_IORD,
        PIN_IOWR,
        PIN_HALT,
        PIN_BUSACK,
};

}  // namespace

PinsKl5c8400::PinsKl5c8400()
    : PinsZ80Base(), _clock(clk_half_min_ns, clk_min_hz) {
    _mems = new MemsZ80Dma();
    _devs = new DevsZ80(USART_BASE, _mems);
    _regs = new RegsZ80(this);
#ifdef TUNE_CLOCK
    _clockInput = clk_hz;
#endif
}

void PinsKl5c8400::resetPins() {
    // RESET_ and #WAIT are asserted first: a glitch on CLK is harmless. CNFG
    // is set before RESET_ rises and never changes.
    pinsMode(PINS_LOW, sizeof(PINS_LOW), OUTPUT, LOW);
    pinsMode(PINS_HIGH, sizeof(PINS_HIGH), OUTPUT, HIGH);
    pinsMode(PINS_INPUT, sizeof(PINS_INPUT), INPUT);
#ifdef TUNE_CLOCK
    const auto hz = _clockInput;
#else
    const auto hz = clk_hz;
#endif
    _clock.begin(hz);
    setClockRate(hz);
    _clock.start();
    delayNanoseconds(reset_ns);
    negate_reset();
    Cycles::reset();
    // #WAIT holds the first fetch, from 0000H.
    prepareWait();
    _regs->setIp(InstZ80::ORG_RESET);
    _regs->save();
}

uint32_t PinsKl5c8400::setClockRate(uint32_t hz) {
    if (hz > clk_max_hz)
        return 0;
    const auto rate = _clock.setRate(hz);
    if (rate) {
        _clkCycles = F_CPU / rate;
        _m1Cycles = _clkCycles / 2 + m1_lag_cycles;
    }
    return rate;
}

// Returns the cycle a strobe starts, held by #WAIT.
Signals *PinsKl5c8400::prepareCycle() const {
    const auto s = Signals::put();
    auto start = ARM_DWT_CYCCNT;
    auto pulses = 0;
    while (!s->getControl()) {
        const uint32_t clocks = s->m1() ? intack_clocks : held_clocks;
        if (ARM_DWT_CYCCNT - start < clocks * _clkCycles)
            continue;
        if (++pulses > cycle_clocks / held_clocks) {
            cli.println("?halt: no bus cycle");
            s->noCycle();
            return s;
        }
        // Held with no strobe, as in an interrupt acknowledge. One sample
        // of #WAIT high lets it go; the next cycle's is over a clock later.
        noInterrupts();
        start = ARM_DWT_CYCCNT;
        negate_wait();
        while (ARM_DWT_CYCCNT - start < _clkCycles + pulse_margin_cycles)
            ;
        assert_wait();
        interrupts();
    }
    start = ARM_DWT_CYCCNT;
    s->getAddress();
    while (ARM_DWT_CYCCNT - start < _m1Cycles)
        ;
    s->getControl();
    return s;
}

Signals *PinsKl5c8400::completeCycle(Signals *s) const {
    if (s->nobus())
        return s;
    if (s->mrd()) {  // Memory read
        if (s->readMemory())
            s->data = mems<MemsZ80Dma>()->read_byte(s->addr);
        s->outData();
    } else if (s->mwr()) {  // Memory write
        s->getData();
        if (s->writeMemory())
            mems<MemsZ80Dma>()->write_byte(s->addr, s->data);
    } else {  // I/O cycles
        const uint8_t ioaddr = s->addr;
        if (s->iord()) {  // I/O read
            if (_devs->isSelected(ioaddr))
                s->data = _devs->read(ioaddr);
            s->outData();
        } else if (s->iowr()) {  // I/O write
            s->getData();
            if (_devs->isSelected(ioaddr))
                _devs->write(ioaddr, s->data);
        }
    }
    // An interrupt here would leave #WAIT high into the next cycle, which
    // then ends unserved.
    noInterrupts();
    negate_wait();
    waitUntil([] { return !Signals::busy(); }, strobe_clocks * _clkCycles);
    // The CPU may drive the bus from its next T1 low.
    s->inputMode();
    assert_wait();
    interrupts();
    Cycles::next();
    return s;
}

// The CPU comes to its next cycle by itself and waits there.
Signals *PinsKl5c8400::prepareWait() const {
    return prepareCycle();
}

Signals *PinsKl5c8400::resumeCycle(uint16_t pc) const {
    const auto s = Signals::put();
    s->getControl();
    s->setAddress(pc);
    return completeCycle(s);
}

Signals *PinsKl5c8400::inject(uint8_t data) const {
    return completeCycle(prepareCycle()->inject(data));
}

uint16_t PinsKl5c8400::execute(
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
        if (s->mrd()) {
            if (inj < len)
                ++inj;
        } else if (s->mwr()) {
            if (cap == 0)
                addr = s->addr;
            if (cap < max && buf)
                buf[cap++] = s->data;
        }
        if (inj >= len && cap >= max) {
            prepareWait();
            return addr;
        }
        s = prepareCycle();
    }
}

bool PinsKl5c8400::isRst38Break(const Signals *org_rst) const {
    // The RST 38H fetch, its two pushes, then this vector fetch.
    const auto rst38h = org_rst->prev(3);
    if (rst38h->data != InstZ80::RST38H)
        return false;
    const auto push_lo = org_rst->prev(1);
    const auto push_hi = org_rst->prev(2);
    if (!push_lo->mwr() || !push_hi->mwr())
        return false;
    // Mode 1, the only interrupt in KC80 mode, also enters at 0038H. It
    // discards the prefetched opcode, which may be a break point's RST
    // 38H, and pushes that opcode's address; RST 38H pushes the address
    // after it.
    const uint16_t pushed = push_lo->data | (push_hi->data << 8);
    if (pushed != static_cast<uint16_t>(rst38h->addr + 1))
        return false;
    if (isBreakPoint(rst38h->addr))
        return true;  // break point
    if (_mems->read(InstZ80::ORG_RST38H) == InstZ80::RST38H)
        return true;  // halt to system
    return false;
}

// Serves memory cycles until one that needs completeCycle(): I/O, one at
// 0038H, or no strobe at all. The data is out before #WAIT lets the CPU go.
// Returns false to halt.
bool PinsKl5c8400::runMemory() const {
    const auto mem = mems<MemsZ80Dma>()->bytes();
    constexpr auto memory = CNTL_MRD | CNTL_MWR;
    while (true) {
        const auto s = Signals::put();
        uint32_t c;
        auto spins = fast_spins;
        while (((c = busRead(CNTL)) & memory) == memory) {
            if ((c & (CNTL_IORD | CNTL_IOWR)) != (CNTL_IORD | CNTL_IOWR) ||
                    --spins == 0)
                return true;
        }
        const auto start = ARM_DWT_CYCCNT;
        const uint32_t lo = PIN(AL);
        const uint32_t hi = PIN(AM);
        const uint16_t addr =
                busValue(AL, lo) | busValue(AM, hi) | busValue(AH, hi);
        if (addr == InstZ80::ORG_RST38H)
            return true;
        const auto read = (c & CNTL_MRD) == 0;
        if (read) {
            s->data = mem[addr];
            s->outData();
        }
        while (ARM_DWT_CYCCNT - start < _m1Cycles)
            ;
        s->setCycle(addr, busRead(CNTL));
        if (!read) {
            s->getData();
            mem[addr] = s->data;
        }
        // As in completeCycle().
        noInterrupts();
        negate_wait();
        waitUntil([] { return !Signals::busy(); }, strobe_clocks * _clkCycles);
        s->inputMode();
        assert_wait();
        interrupts();
        Cycles::next();
        if (s->fetch() && _devs->loop() && haltSwitch())
            return false;
    }
}

Signals *PinsKl5c8400::loop() {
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
                prepareWait();
                return rst38h;
            }
        }
        completeCycle(s);
        if (_devs->loop() && haltSwitch())
            return suspend();
    }
}

void PinsKl5c8400::run() {
    _regs->restore();
    Cycles::reset();
    saveBreakInsts();
    startRunTimer();
    const auto s = loop();
    stopRunTimer();
    if (s)
        Cycles::discard(s);
    restoreBreakInsts();
    disassembleCycles();
    // A failed halt never got the NMI acknowledge, so there is no saved
    // context: keep the registers from the last good save.
    if (s)
        _regs->save();
}

// Bus cycles to wait for the NMI acknowledge; an instruction takes far fewer.
constexpr auto nmi_ack_cycles = 1024;

Signals *PinsKl5c8400::suspend() {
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
            // Park at the fetch RET returns to, where what follows injects.
            prepareWait();
            // The NMI discards the prefetched opcode and pushes its address.
            return s->prev(3);
        }
        completeCycle(s);
    }
    negate_nmi();
    prepareWait();
    cli.println("?halt: no NMI acknowledge");
    return nullptr;
}

bool PinsKl5c8400::rawStep() {
    const auto pc = _regs->nextIp();
    if (_mems->read_byte(pc) == InstZ80::HALT)
        return false;
    // The parked fetch is this instruction's prefetch; the NMI is taken at
    // the end of the instruction it starts.
    resumeCycle(pc);
    const auto s = suspend();
    if (s == nullptr)
        return false;
    Cycles::discard(s);
    return true;
}

bool PinsKl5c8400::step(bool show) {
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

void PinsKl5c8400::assertInt(uint8_t) {
    assert_int();
}

void PinsKl5c8400::negateInt(uint8_t) {
    negate_int();
}

void PinsKl5c8400::printCycles() {
    const auto g = Signals::get();
    const auto cycles = g->diff(Signals::put());
    for (auto i = 0u; i < cycles; ++i) {
        g->next(i)->print();
        idle();
    }
}

const SignalsImpl *PinsKl5c8400::findBacktraceStart() {
    return backtraceStartByFetchCount<Signals>(_lineLimit);
}

void PinsKl5c8400::printBacktrace() {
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

}  // namespace kl5c8400
}  // namespace debugger

// Local Variables:
// mode: c++
// c-basic-offset: 4
// tab-width: 4
// End:
// vim: set ft=cpp et ts=4 sw=4:
