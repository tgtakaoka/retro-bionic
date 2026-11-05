#include "pins_i8086.h"
#include "debugger.h"
#include "devs_d8087.h"
#include "devs_i8086.h"
#include "digital_bus.h"
#include "inst_i8086.h"
#include "mems_i8086.h"
#include "regs_i8086.h"
#include "signals_i8086.h"

namespace debugger {
namespace i8086 {

// clang-format off
/**
 * 8086 maximum mode bus cycle (8086 datasheet, Figure 15), as the D8087
 * and P8086 boards run it.
 *
 * CLK free-runs, 40% of each period high, looped back to P44 (P45 on the
 * D8087 board). The Teensy acts as the 8288: it reads the ports at each
 * falling edge of CLK, and the first read with #S2-#S0 active is T1's,
 * the address still there. READY, held low, keeps the cycle in wait
 * states until the Teensy has served it.
 *
 *         |  T4   |     T1      |     T2      |   T3/Tw     |     T4      |
 *         \_______      \_______      \_______      \_______      \______
 * CLK             /       |      /       |      /       |      /       |
 *         _______  ____________________________________  _______________
 * #S2-#S0 _______><____________status____________________>  passive
 *                   __________    _______________________________________
 * A16-19  ---------X___addr___>--<_______S3-S6 status___________________>
 *                   __________                ____________________
 * AD      ---------X___addr___>--------------<_____read data______>------
 *         _____________________________________________   _______________
 * READY                                                \_/  served, then low
 *
 * Status goes active 110ns at most after T4's rising edge and the address
 * 110ns after T1's falling edge; it holds until T2's. The CPU and the
 * 8087 sample READY on a rising edge (setup 118ns, hold 30ns), and take
 * read data on the falling edge after: T4. Status goes passive 110ns
 * after READY rises.
 *
 * The 8087 takes the bus with #RQ/#GT0 between cycles, and its cycles
 * look the same, S6 high. Without one, #TEST is driven low.
 */
// clang-format on

namespace {

// The bus timing a board's parts take (8086 and 8087 datasheets, NEC
// V-Series Data Book).
struct Timing {
    uint16_t high_min_ns;     // CLK high (TCHCL)
    uint16_t addr_ns;         // address after T1's falling edge (TCLAV)
    uint16_t ready_hold_ns;   // TCHRYX
    uint16_t ready_setup_ns;  // TRYHCH
};
// The CMOS 8 MHz parts: the 80C86A-2/80C88A-2 take CLK high 44ns and low
// 68ns at least, READY 68ns before a rising edge and 20ns after; the
// V20/V30 take READY active by 8ns after the falling edge before the
// rising one. The D8087 board's 8087-1, a 10 MHz part, takes less.
constexpr Timing cmos{44, 70, 20, 68};
const Timing *timing = &cmos;
// The 8087 and the V20/V30 need 2 MHz at least (500ns).
constexpr uint32_t clock_min_hz = 2000000;
// READY rises this long after a rising edge, past its hold. Seeing CLK
// fall and READY rising at the CPU take the lag: READY is written that
// much ahead. It rises 26-72ns after CLK so (V30 at 6 MHz, bench), and the
// V20/V30 want 20-68ns; with 34ns of lag, too late for them at times.
constexpr uint16_t ready_lag_ns = 54;
constexpr auto ready_at_ns = 35;
// T1's status is read this long after its falling edge shows, the address
// after it (bench, 6 MHz): an address read at once was not there yet, and
// the next cycle's status goes active about 60ns past an idle clock's edge.
constexpr uint16_t read_delay_ns = 16;
// Write data and S3-S6 follow T2's falling edge by 110ns at most (60ns
// on the V20/V30).
constexpr auto t2_delay_ns = 120;
// Clocks with no bus cycle before the CPU counts as halted, at the
// slowest rate.
constexpr uint32_t no_status_cycles = 1024 * uint64_t(F_CPU) / clock_min_hz;

const uint8_t PINS_LOW[] = {
        PIN_NMI,
        PIN_INTR,
        PIN_READY,  // every cycle waits
};

const uint8_t PINS_HIGH[] = {
        PIN_RESET,
};

const uint8_t PINS_INPUT[] = {
        PIN_QS0,
        PIN_QS1,
        PIN_RD,
        PIN_LOCK,
        PIN_BHE,
        PIN_RQGT0,
        PIN_RQGT1,
        PIN_A16S,
        PIN_A17S,
        PIN_A18S,
        PIN_A19S,
        PIN_AD0,
        PIN_AD1,
        PIN_AD2,
        PIN_AD3,
        PIN_AD4,
        PIN_AD5,
        PIN_AD6,
        PIN_AD7,
        PIN_AD8,
        PIN_AD9,
        PIN_AD10,
        PIN_AD11,
        PIN_AD12,
        PIN_AD13,
        PIN_AD14,
        PIN_AD15,
};

// The status floats while the bus changes hands; pulled up, it reads
// passive.
const uint8_t PINS_PULLUP[] = {
        PIN_S0,
        PIN_S1,
        PIN_S2,
};

using Clock = PwmClock<PIN_CLK>;

// Reset, and telling the parts apart, run at a rate every part takes; then
// each part runs at its own: 8086, 8088, V30, V20, as vSeries() and bus8()
// index them.
constexpr uint32_t reset_hz = 2500000;
constexpr uint32_t chip_hz[4] = {6000000, 6000000, 6000000, 6000000};
// K's rate, over the part's own until K 99.
uint32_t override_hz;

// The PWM counts the bus clock and the CPU's cycle counter its own, both
// from one PLL.
constexpr uint32_t cycles_per_count = F_CPU / 150000000;
// The PWM's counter runs this many counts ahead of CLK at the pins
// (bench, 2026-12-23); the QS samples follow the counter.
constexpr int cnt_lead = 2;

// CLK is high 40% of a period: a longer high half, for a wider READY
// window, failed on the bench.
uint16_t high_counts(uint16_t period) {
    return (uint32_t(period) * 102) >> 8;
}

uint32_t counts_ns(uint32_t counts) {
    return uint64_t(counts) * 1000000000 / F_BUS_ACTUAL;
}

// CLK's high half is long enough, READY is set up for the 8086's next
// rising edge, and the address is read before T2.
bool clock_fits(uint32_t hz) {
    if (hz == 0)
        return false;
    const uint16_t period = F_BUS_ACTUAL / hz;
    const auto high_ns = counts_ns(high_counts(period));
    const auto period_ns = counts_ns(period);
    return high_ns >= timing->high_min_ns && ready_lag_ns < period_ns &&
           uint32_t(timing->addr_ns + 20) <= period_ns &&
           uint32_t(ready_at_ns + timing->ready_setup_ns) <= period_ns;
}

// CPU cycles per CLK period, from T1's falling edge as seen to READY's
// first rise, in T2, and to T2's write data, and from READY's rise to its
// fall.
uint32_t period_cycles;
uint32_t ready_cycles;
uint32_t release_cycles;
uint32_t t2_cycles;

constexpr uint32_t ns_cycles(uint32_t ns) {
    return ns * (F_CPU / 1000000) / 1000;
}

constexpr auto read_cycles = ns_cycles(read_delay_ns);
// What it takes to work READY's time out and get to waiting for it.
constexpr auto ready_ahead = ns_cycles(20);
// How far past its time READY may still fall.
constexpr auto release_slack = ns_cycles(30);

// CLK's falling edge as last seen, and when. CLK and the cycle counter
// run from one PLL, so the edges after it follow by whole periods, until
// the rate changes or the counter may have wrapped (7s).
uint32_t edge_cycle;
uint32_t edge_ms;

inline bool edge_fresh() {
    return millis() - edge_ms <= 1;
}

inline void forget_edge() {
    edge_ms = millis() - 1000;
}

inline void note_edge(uint32_t fall) {
    edge_cycle = fall;
    edge_ms = millis();
}

void set_counts() {
    forget_edge();
    const auto period = Clock::period();
    const auto high = high_counts(period);
    Clock::setEdges(0, high);
    period_cycles = period * cycles_per_count;
    ready_cycles = (2 * period - high) * cycles_per_count +
                   ns_cycles(ready_at_ns) - ns_cycles(ready_lag_ns);
    release_cycles = (period + high / 2) * cycles_per_count + ns_cycles(10);
    t2_cycles = period_cycles + ns_cycles(t2_delay_ns);
}

// CLK's bit in GPIO6, where P44 and P45 both are.
uint32_t clk_mask = CORE_PIN0_BITMASK;

inline uint8_t read_clk() {
    return (CORE_PIN0_PINREG & clk_mask) ? HIGH : LOW;
}

// Waits for CLK to read |level|, two periods at least before giving up.
// Nothing but the port read is in the loop, so an edge is seen within one:
// polls are counted, not timed, a read taking 9 cycles (bench).
inline bool wait_clk(uint8_t level) {
    const auto mask = clk_mask;
    const auto want = level == HIGH ? mask : 0;
    for (auto polls = period_cycles / 4; polls; --polls) {
        if ((CORE_PIN0_PINREG & mask) == want)
            return true;
    }
    return false;
}

// The cycle count CLK's next rising edge was seen at.
inline uint32_t wait_rise() {
    wait_clk(LOW);
    wait_clk(HIGH);
    return ARM_DWT_CYCCNT;
}

// The cycle count to write READY at: in the first high half of CLK after
// T1's that is still ahead.
inline uint32_t ready_time() {
    if (!edge_fresh()) {  // the cycle was held, or the rate changed
        wait_clk(HIGH);
        wait_clk(LOW);
        note_edge(ARM_DWT_CYCCNT);
    }
    const auto first = edge_cycle + ready_cycles;
    // Too close ahead, READY would be written late: the next one, then.
    const auto now = ARM_DWT_CYCCNT + ready_ahead;
    const auto past = now - first;
    return int32_t(past) < 0 ? first
                             : now + period_cycles - past % period_cycles;
}

// A new rate starts at the PWM's next reload: after boot, a period of the
// core's default rate (223us) on.
bool clk_toggles() {
    const auto start = ARM_DWT_CYCCNT;
    while (!(wait_clk(LOW) && wait_clk(HIGH) && wait_clk(LOW))) {
        if (ARM_DWT_CYCCNT - start >= F_CPU / 1000)  // 1ms
            return false;
    }
    return true;
}

void negate_reset() {
    digitalWriteFast(PIN_RESET, LOW);
}

// #S2-#S0 as a number, from the ports as read.
inline uint8_t status_of(uint32_t p7, uint32_t p9) {
    const auto s01 = busValue(S01, p7);  // #S1, #S0
    const auto s2 = (busValue(CNTL, p9) & 0x10) != 0;
    return (s2 ? 4 : 0) | ((s01 & 1) ? 2 : 0) | ((s01 & 2) ? 1 : 0);
}

// #S2-#S0 as a number.
inline uint8_t read_status() {
    const auto s01 = busRead(S01);  // #S1, #S0
    const auto s2 = (busRead(CNTL) & 0x10) != 0;
    return (s2 ? 4 : 0) | ((s01 & 1) ? 2 : 0) | ((s01 & 2) ? 1 : 0);
}

inline bool status_passive() {
    return busRead(S01) == 3 && (busRead(CNTL) & 0x10) != 0;
}

// Waits for the status to read |passive|, |limit| CPU cycles at most.
inline bool wait_status(bool passive, uint32_t limit) {
    const auto start = ARM_DWT_CYCCNT;
    for (;;) {
        for (uint_fast8_t i = 0; i < 8; ++i) {
            if (status_passive() == passive)
                return true;
        }
        if (ARM_DWT_CYCCNT - start >= limit)
            return false;
    }
}

// NMI takes a rising edge, latched; negate once its vector was read.
void assert_nmi() {
    digitalWriteFast(PIN_NMI, HIGH);
}

void negate_nmi() {
    digitalWriteFast(PIN_NMI, LOW);
}

}  // namespace

PinsI8086::PinsI8086(bool fpu)
    : PinsI8086Base(fpu), _clock(cmos.high_min_ns, clock_min_hz) {
    _mems = new MemsI8086(fpu ? "8087" : "off");
    _devs = fpu ? new DevsD8087(_mems) : new DevsI8086(_mems);
    _regs = new RegsI8086(this);
#ifdef TUNE_CLOCK
    _clockInput = reset_hz;
#endif
}

#ifdef TUNE_CLOCK
bool PinsI8086::setClockInput(uint32_t hz) {
    if (hz < 100000) {
        const auto n = hz / 1000;
        if (n == 91) {  // DIAG: the ring raw, for a host replay
            dumpQueue();
            return true;
        } else if (n == 93) {  // DIAG: the backtrace again, and its QS check
            if (_qsMode == QS_RAW || !_qs.frozen() || !printExecuted(true))
                printCycles();
            return true;
        } else if (n == 94) {  // DIAG: backtrace by QS pairs, QS0, or raw
            _qsMode = _qsMode == QS_PAIR   ? QS_ZERO
                      : _qsMode == QS_ZERO ? QS_RAW
                                           : QS_PAIR;
            cli.println(_qsMode == QS_PAIR   ? "QS pair backtrace"
                        : _qsMode == QS_ZERO ? "QS0 backtrace"
                                             : "raw backtrace");
            return true;
        } else if (n == 99) {
            override_hz = 0;
            applyChipClock();
            return true;
        }
        return false;
    }
    if (!clock_fits(hz))
        return false;
    // The rate reloads at a period start, so the running clock never
    // glitches.
    const auto rate = _clock.setRate(hz);
    if (rate == 0)
        return false;
    override_hz = hz;
    _clockInput = rate;
    set_counts();
    return true;
}
#endif

// Reset starts at FFFF0H; the CPU waits in that fetch, the registers are
// read there.
void PinsI8086::resetPins() {
    pinsMode(PINS_HIGH, sizeof(PINS_HIGH), OUTPUT, HIGH);
    pinsMode(PINS_LOW, sizeof(PINS_LOW), OUTPUT, LOW);
    pinsMode(PINS_INPUT, sizeof(PINS_INPUT), INPUT);
    pinsMode(PINS_PULLUP, sizeof(PINS_PULLUP), INPUT_PULLUP);
    // The 8087's BUSY, or low so WAIT falls through. An empty 8087
    // socket leaves BUSY and INT open: pulled low until reset knows. The
    // D8087 board ties MN/#MX low; the P8086 board's is driven low.
    if (_fpu) {
        pinMode(PIN_TEST, INPUT_PULLDOWN);
        pinMode(PIN_INT, INPUT_PULLDOWN);
        pinMode(PIN_CLKIN_FPU, INPUT);
        clk_mask = CORE_PIN1_BITMASK;
    } else {
        pinMode(PIN_CLKIN, INPUT);
        clk_mask = CORE_PIN0_BITMASK;
        pinMode(PIN_TEST, OUTPUT);
        digitalWriteFast(PIN_TEST, LOW);
        pinMode(PIN_MNMX, OUTPUT);
        digitalWriteFast(PIN_MNMX, LOW);  // maximum mode
    }
    // RESET is held high: a glitch on CLK is harmless.
    _clock.begin(reset_hz);
    _clock.start();
    _qs.begin();
    set_counts();
    if (!clk_toggles())
        cli.println(_fpu ? "?CLK on P45" : "?CLK on P44");

    // RESET must be high 4 clocks at least, MN/#MX set before.
    delayNanoseconds(16 * (1000000000 / clock_min_hz));
    Cycles::reset();
    _latched = false;
    negate_reset();
    // Read as an 8086's; the 8088 has no #BHE, which stays high.
    _bus8 = false;
    auto s = prepareCycle();
    const auto bus8 = s && !s->bhe();
    if (bus8) {
        s->setBus8(true);
        s->setStatus(read_status());  // still in its wait states
    }
    if (parkAtReset(s, bus8))
        applyChipClock();
    // The first reset after power-up can tell the parts apart wrongly; the
    // second one never has.
    static bool once;
    if (!once) {
        once = true;
        resetPins();
    }
}

// The part's own rate, or K's; the CPU waits parked meanwhile.
void PinsI8086::applyChipClock() {
    const auto chip = chip_hz[(_v_series ? 2 : 0) + (_bus8 ? 1 : 0)];
    const auto hz = override_hz ? override_hz : chip;
    if (!clock_fits(hz))
        return;
    const auto rate = _clock.setRate(hz);
    if (rate == 0)
        return;
#ifdef TUNE_CLOCK
    _clockInput = rate;
#endif
    set_counts();
}

// Waits for the next bus cycle and holds it in wait states, its address
// and status read. Null when the CPU shows none: halted.
Signals *PinsI8086::prepareCycle() {
    if (!_latched) {
        noInterrupts();
        _latched = latchCycle();
        interrupts();
        if (!_latched)
            return nullptr;
    }
    _latched = false;
    auto s = Signals::put();
    *s = _latch;
    s->clear();  // neither injected nor captured yet
    _seenAt[s->pos()] = _latchSeen;
    // A fetch goes through CS and is never the 8087's, and a read has no
    // data to take: no need for T2, unless S3-S6 tell a vector read, or the
    // 8087's own cycle (S6).
    if (_latchStatus == Signals::STATUS_CODE ||
            (!_fpu && _latchStatus == Signals::STATUS_READ &&
                    !InstI8086::vector(s->addr))) {
        s->setSegment(_latchStatus == Signals::STATUS_CODE ? SEG_CS : SEG_DS);
        return s;
    }
    // On to T2's write data and S3-S6, a period on from T1's falling edge;
    // late is harmless, as the CPU waits in T3 for READY.
    while (ARM_DWT_CYCCNT - _latchSeen < t2_cycles)
        ;
    s->getSegment();
    return s;
}

// Waits, interrupts masked, for the next cycle's T1 and reads its address
// into _latch, not the ring: while the ring is held, the head is still the
// cycle the caller is finishing. False when the CPU shows none.
//
// Entered before T4's falling edge. The status is read first, ahead of the
// next cycle's going active after an idle clock; then the address, and
// A16-A19, #BHE and the status once more: a status still changing is an
// idle clock's. A16-A19 and #BHE turn to status at T2's falling edge.
bool PinsI8086::latchCycle() {
    const auto start = ARM_DWT_CYCCNT;
    for (;;) {
        if (!wait_clk(HIGH) || !wait_clk(LOW))
            return false;
        const auto fall = ARM_DWT_CYCCNT;
        while (ARM_DWT_CYCCNT - fall < read_cycles)
            ;
        const uint32_t s7 = PIN(AH);
        const uint32_t s9 = PIN(CNTL);
        const auto status = status_of(s7, s9);
        if (status != Signals::STATUS_PASSIVE) {
            const uint32_t p6 = PIN(AD);
            const uint32_t p7 = PIN(AH);
            const uint32_t p9 = PIN(CNTL);
            if (status_of(p7, p9) == status) {
                _latchSeen = fall;
                note_edge(fall);
                _latch.setAddr(_bus8, busValue(AH, p7) | busValue(AD, p6),
                        (busValue(CNTL, p9) & 0x08) == 0);  // #BHE
                _latchStatus = status;
                _latch.setStatus(status);
                return true;
            }
        }
        if (ARM_DWT_CYCCNT - start >= no_status_cycles)
            return false;
    }
}

Signals *PinsI8086::completeCycle(Signals *s) {
    const auto drive = s->read() || s->intAck();
    if (drive) {
        if (s->readMemory())
            retrieveData(s);
        s->outData();
    } else if (s->write()) {
        s->getData();
        if (s->writeMemory())
            storeData(s);
    }
    // Masked: READY rises just after a rising edge: the 8086 takes it at
    // the next one, the V20/V30 at the falling edge before; either way T4
    // starts at the falling edge after that. Seeing an edge and writing
    // READY take longer than a high half, so READY is timed from T1's
    // edge. The read data goes at once: the base board's bus holder keeps
    // it through T4's falling edge. Once the status has gone passive,
    // READY falls past its hold and the next cycle is waited for at once,
    // before T4's falling edge.
    noInterrupts();
    asm volatile("dsb" ::: "memory");  // the read data out first
    const auto raise = ready_time();
    while (int32_t(ARM_DWT_CYCCNT - raise) < 0)
        ;
    digitalWriteFast(PIN_READY, HIGH);
    if (drive)
        s->inputMode();
    wait_status(true, 2 * period_cycles);
    // Taken a clock late, READY falls a clock later, clear of its hold.
    auto release = raise + release_cycles;
    while (int32_t(ARM_DWT_CYCCNT - release) > int32_t(release_slack))
        release += period_cycles;
    while (int32_t(ARM_DWT_CYCCNT - release) < 0)
        ;
    digitalWriteFast(PIN_READY, LOW);
    // Still masked: the next T1 follows within a clock, and an interrupt
    // taken now would miss its address. READY then holds that cycle; the
    // ring can wait.
    _latched = latchCycle();
    Cycles::next();
    interrupts();
    return s;
}

bool PinsI8086::parkAtReset(Signals *s, bool bus8) {
    const auto reset =
            InstI8086::physical(InstI8086::RESET_CS, InstI8086::RESET_IP);
    _bus8 = bus8;
    if (s)
        s->setBus8(bus8);
    if (s == nullptr || !s->read() || !s->memory() || s->addr != reset) {
        cli.print("?reset: ");
        if (s)
            s->print();
        else
            cli.println();
        return false;
    }
    auto regs = this->regs<RegsI8086>();
    regs->parkAt(InstI8086::RESET_CS, InstI8086::RESET_IP);
    regs->save();
    _v_series = regs->probeVSeries();
    _npx = _fpu && regs->probeNpx();
    if (_fpu)
        static_cast<DevsD8087 *>(_devs)->setNpx(_npx);
    return true;
}

bool PinsI8086::npxBusy() const {
    return digitalReadFast(PIN_TEST) != LOW;
}

// Stops the ring just past CLK's rising edge, before that period's
// sample: the latest sample is then the previous period's, a known time
// back. The samples follow the PWM's count 0 by delay() counts.
void PinsI8086::freezeQs() {
    const auto sample = (_qs.delay() - cnt_lead) * cycles_per_count;
    noInterrupts();
    const auto rise = wait_rise();
    _qs.freeze(rise - period_cycles + sample);
    interrupts();
}

// The clock runs on at the prompt; nothing to keep up.
void PinsI8086::idle() {}

// Type 2 raises NMI, an edge the CPU latches and the trap negates; any
// other type raises INTR, high while a device's vector() is pending.
void PinsI8086::assertNmi() {
    assert_nmi();
}

void PinsI8086::negateNmi() {
    negate_nmi();
}

uint32_t PinsI8086::clockCycles() const {
    return period_cycles;
}

void PinsI8086::assertInt(uint8_t name) {
    if (name == InstI8086::VEC_NMI) {
        assert_nmi();
    } else {
        digitalWriteFast(PIN_INTR, HIGH);
    }
}

void PinsI8086::negateInt(uint8_t name) {
    if (name != InstI8086::VEC_NMI)
        digitalWriteFast(PIN_INTR, _devs->vector() ? HIGH : LOW);
}

}  // namespace i8086
}  // namespace debugger

// Local Variables:
// mode: c++
// c-basic-offset: 4
// tab-width: 4
// End:
// vim: set ft=cpp et ts=4 sw=4:
