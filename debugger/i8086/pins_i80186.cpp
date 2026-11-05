#include "pins_i80186.h"
#include "debugger.h"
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
 * 80C186XL bus cycle in queue status mode (80C186XL datasheet, Figures 6,
 * 7 and 13); docs/arch/i8086.md explains it. A T-state starts at CLKOUT's
 * falling edge; ARDY, low, holds the cycle until the Teensy has served it.
 *
 *         |  T4   |     T1      |     T2      |     Tw      |     T3      |     T4      |
 *         \_______      \_______      \_______      \_______      \_______      \______
 * CLKOUT          /       |      /       |      /       |      /       |      /       |
 *         _______  ______________________________________________  _____________________
 * #S2-#S0 _______><____________status________________________________>     passive
 *                   __________                 _____________________________________
 * AD      ---------X___addr___>---------------<__________read data__________________>---
 *                                                     ___________________________
 * ARDY    ___________________________________________/                           \_____
 *                     ^              ^             ^                 ^           ^
 *                   address      write data,     served          passive     read data
 *                   read         or bus floated                  seen        released
 *
 * ATTENTION: a chip-select range set to ignore bus ready (R2) runs unheld
 * too, and the debugger would lose it; no sample sets one.
 *
 * The 80C187's cycles on the BionicN80C187 board, at I/O 00F8H-00FFH,
 * wait for ARDY too, but the Teensy only watches: the board's 74AHC139
 * strobes the 80C187 from #NPS, #DEN and DT/#R.
 */
// clang-format on

namespace {

// The 80C186XL20's timing (80C186XL datasheet), from a CLKOUT edge as
// read.
constexpr auto x1_half_ns = 10;  // TCLCK, TCHCK
constexpr auto addr_ns = 27 + 13;  // TCLAV
constexpr auto data_ns = 27 + 13;  // TCLDV; TCLAZ 20
constexpr auto hold_ns = 3 + 7;    // TCLDX
// X1's rate at reset, slow and safe; then the run's, or K's. CLKOUT runs
// at half. The part is static: any rate down to PwmClock's floor will do.
constexpr uint32_t reset_hz = 4000000;
constexpr uint32_t run_hz = 12500000;
constexpr uint32_t x1_min_hz = 1000000;
// CLKOUT periods with no bus cycle before the CPU counts as halted: far
// longer than its longest instruction, or an 80C187 instruction it waits
// for.
constexpr uint32_t no_status_clocks = 4096;
// The Peripheral Control Block, where reset leaves it.
constexpr uint32_t PCB_BASE = 0xFF00;
// The 80C187's I/O ports, 00F8H-00FFH.
constexpr uint32_t NPX_BASE = 0x00F8;

using Clock = PwmClock<PIN_X1>;

const uint8_t PINS_LOW[] = {
        PIN_NMI,
        PIN_INT0,
        PIN_ARDY,  // every cycle waits
        PIN_HOLD,
        PIN_RDQSMD,  // queue status mode
        PIN_RES,
};

const uint8_t PINS_INPUT[] = {
        PIN_QS0,
        PIN_QS1,
        PIN_BHE,
        PIN_ALE2,
        PIN_CLKOUT,
        PIN_DEN,
        PIN_HLDA,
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

// The status floats in bus hold; pulled up, it reads passive.
const uint8_t PINS_PULLUP[] = {
        PIN_S0,
        PIN_S1,
        PIN_S2,
};

// CPU cycles per CLKOUT period.
uint32_t period_cycles;
// The queue status sample timer, X1's PWM's neighbour: both count the bus
// clock, so its phase to CLKOUT holds once found.
auto &sample_sm = IMXRT_FLEXPWM3.SM[2];
// Bus clocks from reading CLKOUT's edge to reading the timer's count.
constexpr uint16_t sample_lag = 4;
// K's X1 rate, over the run's until K 99.
uint32_t override_hz;

// Waits for CLKOUT to read |level|, two periods at most.
inline bool wait_clkout(uint8_t level) {
    const auto start = ARM_DWT_CYCCNT;
    while (digitalReadFast(PIN_CLKOUT) != level) {
        if (ARM_DWT_CYCCNT - start >= 2 * period_cycles)
            return false;
    }
    return true;
}

inline void wait_fall() {
    wait_clkout(HIGH);
    wait_clkout(LOW);
}

// The cycle count CLKOUT's next rising edge was seen at.
inline uint32_t wait_rise() {
    wait_clkout(LOW);
    wait_clkout(HIGH);
    return ARM_DWT_CYCCNT;
}

bool clkout_toggles() {
    return wait_clkout(LOW) && wait_clkout(HIGH) && wait_clkout(LOW);
}

// Runs the sample timer at CLKOUT's period, |x1| bus clocks twice, and
// moves its compare to half a period after CLKOUT rises.
void time_samples(uint16_t x1) {
    const uint16_t period = 2 * x1;
    auto &pwm = IMXRT_FLEXPWM3;
    sample_sm.CTRL = FLEXPWM_SMCTRL_FULL | FLEXPWM_SMCTRL_LDMOD;
    sample_sm.INIT = 0;
    sample_sm.VAL1 = period - 1;
    sample_sm.VAL2 = 0;
    sample_sm.TCTRL = FLEXPWM_SMTCTRL_OUT_TRIG_EN(1 << 2);
    pwm.MCTRL |= FLEXPWM_MCTRL_LDOK(1 << 2);
    // Restart the count, which may be past the new period.
    sample_sm.CTRL2 = FLEXPWM_SMCTRL2_FRCEN | FLEXPWM_SMCTRL2_FORCE;
    sample_sm.CTRL2 = 0;
    pwm.MCTRL |= FLEXPWM_MCTRL_RUN(1 << 2);
    noInterrupts();
    wait_rise();
    const uint16_t rise = sample_sm.CNT;
    interrupts();
    sample_sm.VAL2 = (rise + period - sample_lag + period / 2) % period;
    pwm.MCTRL |= FLEXPWM_MCTRL_LDOK(1 << 2);
}

// #S2-#S0 as a number, from GPIO9 as read.
inline uint8_t status_of(uint32_t p9) {
    return (busValue(CNTL, p9) >> 2) & 7;
}

inline uint8_t read_status() {
    return status_of(PIN(CNTL));
}

bool wait_passive() {
    const auto start = ARM_DWT_CYCCNT;
    while (read_status() != Signals::STATUS_PASSIVE) {
        if (ARM_DWT_CYCCNT - start >= no_status_clocks * period_cycles)
            return false;
    }
    return true;
}

void negate_reset() {
    digitalWriteFast(PIN_RES, HIGH);
}

// NMI takes a rising edge, latched; negate once its vector was read.
void assert_nmi() {
    digitalWriteFast(PIN_NMI, HIGH);
}

void negate_nmi() {
    digitalWriteFast(PIN_NMI, LOW);
}

}  // namespace

PinsI80186::PinsI80186(bool npx)
    : PinsI8086Base(npx, QsTracker::N80C186),
      _clock(x1_half_ns, x1_min_hz),
      _clockInput(reset_hz) {
    _mems = new MemsI8086(npx ? "80C187" : "off");
    _devs = new DevsI8086(_mems);
    _regs = new RegsI8086(this);
}

// X1 at |hz|, from its next period; false for a rate the CPU can't take.
bool PinsI80186::setRate(uint32_t hz) {
    const auto rate = _clock.setRate(hz);
    if (rate == 0)
        return false;
    _clockInput = rate;
    delayMicroseconds(4);  // two periods at the slowest
    // Not prescaled at x1_min_hz and above.
    period_cycles =
            2 * uint32_t(Clock::period()) * (F_CPU_ACTUAL / F_BUS_ACTUAL);
    time_samples(Clock::period());
    return true;
}

#ifdef TUNE_CLOCK
// K 91, 93 and 94 as on the P8086, K 99 back to the run's rate; any other
// value is X1's rate.
bool PinsI80186::setClockInput(uint32_t hz) {
    if (hz < 100000) {
        const auto n = hz / 1000;
        if (n == 91) {  // DIAG: the ring raw, for a host replay
            dumpQueue();
        } else if (n == 93) {  // DIAG: the backtrace again, and its QS check
            if (_qsMode == QS_RAW || !_qs.frozen() || !printExecuted(true))
                printCycles();
        } else if (n == 94) {  // DIAG: backtrace by QS pairs, QS0, or raw
            _qsMode = _qsMode == QS_PAIR   ? QS_ZERO
                      : _qsMode == QS_ZERO ? QS_RAW
                                           : QS_PAIR;
        } else if (n == 99) {
            override_hz = 0;
            return setRate(run_hz);
        } else {
            return false;
        }
        return true;
    }
    if (!setRate(hz))
        return false;
    override_hz = hz;
    return true;
}
#endif

// Reset starts at FFFF0H; the CPU waits in that fetch, the registers are
// read there.
void PinsI80186::resetPins() {
    pinsMode(PINS_LOW, sizeof(PINS_LOW), OUTPUT, LOW);
    pinsMode(PINS_INPUT, sizeof(PINS_INPUT), INPUT);
    pinsMode(PINS_PULLUP, sizeof(PINS_PULLUP), INPUT_PULLUP);
    // The 80C187's BUSY, high through its reset, puts the CPU in Enhanced
    // Mode; without one, #TEST low keeps Compatible Mode and WAIT falls
    // through.
    if (_fpu) {
        pinMode(PIN_TEST, INPUT);
    } else {
        pinMode(PIN_TEST, OUTPUT);
        digitalWriteFast(PIN_TEST, LOW);
    }
    // #RES is low: a glitch on X1 is harmless.
    _clock.begin(reset_hz);
    _clock.start();
    setRate(reset_hz);
    _qs.begin();
    if (!clkout_toggles())
        cli.println("?CLKOUT");
    // #RES low 4 clocks at least.
    delayNanoseconds(16 * 2 * (1000000000 / reset_hz));
    Cycles::reset();
    _latched = _taken = 0;
    negate_reset();
    if (parkAtReset(prepareCycle()))
        setRate(override_hz ? override_hz : run_hz);
}

bool PinsI80186::pcb(const Signals *s) const {
    return s->io() && !s->intAck() && !s->halt() &&
           (s->addr & 0xFF00) == PCB_BASE;
}

bool PinsI80186::npx(const Signals *s) const {
    return _fpu && s->io() && !s->intAck() && !s->halt() &&
           (s->addr & 0xFFF8) == NPX_BASE;
}

// The next bus cycle, held in wait states, its address and status read,
// and a write's data. Null when the CPU shows none: halted.
Signals *PinsI80186::prepareCycle() {
    if (_taken == _latched) {
        _latched = _taken = 0;
        noInterrupts();
        latchCycles();
        interrupts();
        if (_latched == 0)
            return nullptr;
    }
    const auto &l = _latches[_taken++];
    auto s = Signals::put();
    *s = l.signals;
    _seenAt[s->pos()] = l.seen;
    return s;
}

// Reads cycles ahead, interrupts masked: the next one, and the one after
// each the CPU serves itself. False when the CPU shows none.
bool PinsI80186::latchCycles() {
    while (_latched < LATCHES) {
        auto &l = _latches[_latched];
        if (!latchCycle(l))
            break;
        ++_latched;
        if (!pcb(&l.signals))
            break;
        // On to its T4, which the CPU ends by itself.
        if (wait_passive())
            wait_fall();
    }
    return _latched != 0;
}

// Waits for a cycle's status and reads it into |l| up to T2, its address
// and a write's data. False when the CPU shows none.
bool PinsI80186::latchCycle(Latch &l) {
    const auto start = ARM_DWT_CYCCNT;
    while (read_status() == Signals::STATUS_PASSIVE) {
        if (ARM_DWT_CYCCNT - start >= no_status_clocks * period_cycles)
            return false;
    }
    l.seen = ARM_DWT_CYCCNT;
    // T4 or an idle state, past its rising edge; on to T1's address. With
    // CLKOUT low already, T1 has begun.
    if (digitalReadFast(PIN_CLKOUT) == HIGH)
        wait_clkout(LOW);
    delayNanoseconds(addr_ns);
    // One read of each port: the address, #BHE and the status.
    const uint32_t p6 = PIN(AD);
    const uint32_t p7 = PIN(AH);
    const uint32_t p9 = PIN(CNTL);
    auto &s = l.signals;
    s.setAddr(false, busValue(AH, p7) | busValue(AD, p6),
            ((p7 >> BHE_BIT) & 1) == 0);
    const auto status = status_of(p9);
    s.setStatus(status);
    s.clear();  // neither injected nor captured yet
    // No segment in S3-S6: a fetch, and a read of the debugger's vectors,
    // go through CS.
    const auto cs = status == Signals::STATUS_CODE ||
                    (status == Signals::STATUS_READ &&
                            InstI8086::vector(s.addr));
    s.setSegment(cs ? SEG_CS : SEG_DS);
    // T2: a write's data shows, or the CPU lets the bus go for a read's.
    wait_fall();
    delayNanoseconds(data_ns);
    if (s.write())
        s.getData();
    return true;
}

Signals *PinsI80186::completeCycle(Signals *s) {
    // The CPU ended it already.
    if (pcb(s)) {
        Cycles::next();
        return s;
    }
    // The 80C187 serves its own cycles.
    const auto drive = (s->read() || s->intAck()) && !npx(s);
    if (drive) {
        if (s->readMemory())
            retrieveData(s);
        s->outData();
    } else if (s->write() && s->writeMemory()) {
        storeData(s);
    }
    // Masked: the read data must stay through T4's falling edge, and the
    // next cycle's T1 follows within a clock.
    noInterrupts();
    digitalWriteFast(PIN_ARDY, HIGH);
    if (wait_passive())
        wait_fall();
    delayNanoseconds(hold_ns);
    if (drive)
        s->inputMode();
    digitalWriteFast(PIN_ARDY, LOW);
    // The next address shows for only two clocks from here; the ring can wait.
    _latched = _taken = 0;
    latchCycles();
    Cycles::next();
    interrupts();
    return s;
}

bool PinsI80186::parkAtReset(Signals *s) {
    const auto reset =
            InstI8086::physical(InstI8086::RESET_CS, InstI8086::RESET_IP);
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
    return true;
}

// Stops the ring a quarter period after a rising edge of CLKOUT: the
// sample of the period before has landed, this period's waits for the
// falling edge. A sample counts from half a period after its rising edge,
// so a cycle whose status showed after that edge sorts before it.
void PinsI80186::freezeQs() {
    const auto half = period_cycles / 2;
    noInterrupts();
    const auto rise = wait_rise();
    while (ARM_DWT_CYCCNT - rise < half / 2)
        ;
    _qs.freeze(rise - half);
    interrupts();
}

uint32_t PinsI80186::clockCycles() const {
    return period_cycles;
}

void PinsI80186::assertNmi() {
    assert_nmi();
}

void PinsI80186::negateNmi() {
    negate_nmi();
}

// Type 2 raises NMI, an edge the CPU latches and the trap negates; any
// other type raises INT0, level-triggered in cascade mode, high while a
// device's vector() is pending: the CPU reads the vector in its INTA
// cycles.
void PinsI80186::assertInt(uint8_t name) {
    if (name == InstI8086::VEC_NMI) {
        assert_nmi();
    } else {
        digitalWriteFast(PIN_INT0, HIGH);
    }
}

void PinsI80186::negateInt(uint8_t name) {
    if (name != InstI8086::VEC_NMI)
        digitalWriteFast(PIN_INT0, _devs->vector() ? HIGH : LOW);
}

}  // namespace i8086
}  // namespace debugger

// Local Variables:
// mode: c++
// c-basic-offset: 4
// tab-width: 4
// End:
// vim: set ft=cpp et ts=4 sw=4:
