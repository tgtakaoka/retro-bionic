#include "pins_tms320c2x.h"
#include "debugger.h"
#include "devs_tms320.h"
#include "inst_tms320c2x.h"
#include "mems_tms320c2x.h"
#include "regs_tms320c2x.h"
#include "signals_tms320c2x.h"

namespace debugger {
namespace tms320c2x {

using tms320c2x::InstTms320C2X;
using tms320c2x::RegsTms320C2X;
using Inst = InstTms320C2X;

// clang-format off
/**
 * TMS320C25/C26 bus cycle, no wait states
 *         __    __    __    __    __    __
 * CLKIN _|  |__|  |__|  |__|  |__|  |__|  |_
 *       _______             ___________
 * CLKOUT1      \___________/           \____
 *       ___ ________________________ _______
 *  ADDR ___X________________________X_______
 *       ______             ___________
 *  #STRB      \___________/           \_____
 *               ___________
 *  DATA -------<___________>----------------
 *
 * Each signal follows a rising CLKIN edge by 25-60 ns; a CLKIN period is
 * one quarter phase Q, #STRB low for 2Q. The CPU reads data at #STRB
 * rising, 40 ns setup and 0 hold; a write's data is valid 2Q-45 ns before
 * #STRB rises.
 *
 * The C25 is dynamic: CLKIN runs free from FlexPWM3 from reset on and
 * never stops. READY rests low, so every cycle waits with #STRB low until
 * it is served; READY then rises until #STRB does.
 */
// tc(C): min 97.7, max 597 ns; CLKOUT1 cycle time, 4 CLKIN periods
// clang-format on

namespace {

// fx: 6.7-40.96 MHz. A cycle waits for READY in whole CLKOUT1 periods, so
// a fast clock wastes less of the Teensy's service time; 18.75 MHz is the
// PWM's rate nearest 20 MHz. K in a TUNE_CLOCK build sets another rate.
constexpr uint32_t clock_input_hz = 18750000;
constexpr uint32_t clock_input_min_hz = 6700000;
// CLKIN's high and low times at least this
constexpr auto clkin_half_min_ns = 20;
// Teensy cycles in a CLKIN period at the slowest rate, so the waits below
// hold at any rate
constexpr uint32_t clkin_max_cycles = F_CPU / clock_input_min_hz;
// #RS low at least 3 CLKOUT1 cycles
constexpr auto reset_ns = 24 * (1000000000 / clock_input_min_hz);
// READY high to #STRB rising: a wait state or two
constexpr auto ready_clocks = 16;
// #STRB low to a write's data valid: 2Q-45 ns before #STRB rises
constexpr auto write_data_ns = 45;
// CLKOUT1 edges that show the PWM reached the CPU, and how long to wait
constexpr auto clkout_edges = 16;
constexpr uint32_t clkout_wait_us = 2000;
// bus cycles an injection or a step may take before giving up: more than
// a repeated table instruction makes
constexpr uint_fast16_t bound_cycles = 1000;

const uint8_t PINS_LOW[] = {
        PIN_RS,
        PIN_ASEL,
        PIN_READY,
};

const uint8_t PINS_HIGH[] = {
        PIN_BIO,
        PIN_INT0,
        PIN_INT1,
};

const uint8_t PINS_INPUT[] = {
        PIN_PS,
        PIN_DS,
        PIN_IS,
        PIN_RW,
        PIN_STRB,
        PIN_XF,
        PIN_CLKOUT1,
        PIN_D0,
        PIN_D1,
        PIN_D2,
        PIN_D3,
        PIN_D4,
        PIN_D5,
        PIN_D6,
        PIN_D7,
        PIN_D8,
        PIN_D9,
        PIN_D10,
        PIN_D11,
        PIN_D12,
        PIN_D13,
        PIN_D14,
        PIN_D15,
        PIN_AL0,
        PIN_AL1,
        PIN_AL2,
        PIN_AL3,
        PIN_AH0,
        PIN_AH1,
        PIN_AH2,
        PIN_AH3,
};

// Let the waiting cycle end: READY high until #STRB rises, then low again
// well before the next cycle samples it. Masked: an interrupt could
// outlast the gap between strobes and let the next cycle end unserved.
inline void raise_ready() {
    noInterrupts();
    digitalWriteFast(PIN_READY, HIGH);
}

inline void lower_ready() {
    const uint32_t start = ARM_DWT_CYCCNT;
    while (digitalReadFast(PIN_STRB) == LOW &&
            ARM_DWT_CYCCNT - start < ready_clocks * clkin_max_cycles)
        ;
    digitalWriteFast(PIN_READY, LOW);
    interrupts();
}

void end_cycle() {
    raise_ready();
    lower_ready();
}

// The emulated memory's words, read directly on the fetch path.
inline uint16_t prog(uint16_t addr) {
    return reinterpret_cast<const uint16_t *>(DmaMemory::byteAt(0))[addr];
}

// The PWM's first pulse waits for a reload: count CLKOUT1 edges.
bool clkout_running() {
    auto level = digitalReadFast(PIN_CLKOUT1);
    auto edges = 0;
    const auto start = micros();
    while (micros() - start < clkout_wait_us) {
        const auto now = digitalReadFast(PIN_CLKOUT1);
        if (now != level && ++edges >= clkout_edges)
            return true;
        level = now;
    }
    return false;
}

void negate_reset() {
    digitalWriteFast(PIN_RS, HIGH);
}

// ATTENTION: bench profiling, temporary. K 5 starts it, K 6 prints it.
namespace prof {
bool on = false;
uint32_t detect, addr, ready, ended;
uint64_t sum[4];
uint32_t count;
void reset() {
    for (auto &v : sum)
        v = 0;
    count = 0;
}
}  // namespace prof

// I/O ports are A0-A3 of an #IS cycle
constexpr uint16_t port(uint16_t addr) {
    return addr & 0xF;
}

}  // namespace

PinsTms320C2X::PinsTms320C2X()
    : _clock(clkin_half_min_ns, clock_input_min_hz), _clockHz(clock_input_hz) {
    _devs = new tms320::DevsTms320();
    auto regs = new RegsTms320C2X(this);
    _regs = regs;
    _mems = new MemsTms320C2X(regs);
}

#ifdef TUNE_CLOCK
uint32_t PinsTms320C2X::clockInput() const {
    return _clockHz;
}

bool PinsTms320C2X::setClockInput(uint32_t hz) {
    if (hz < 10000) {
        experiment(hz / 1000);
        return true;
    }
    const auto rate = _clock.setRate(hz);
    if (rate == 0)
        return false;
    _clockHz = rate;
    return true;
}
#endif

void PinsTms320C2X::resetPins() {
    pinsMode(PINS_HIGH, sizeof(PINS_HIGH), OUTPUT, HIGH);
    pinsMode(PINS_INPUT, sizeof(PINS_INPUT), INPUT);
    pinsMode(PINS_LOW, sizeof(PINS_LOW), OUTPUT, LOW);
    // The CPU is in reset: a glitch on CLKIN is harmless.
    _clock.begin(_clockHz);
    _clock.start();
    if (!clkout_running())
        cli.println("?reset: no CLKOUT1");
    delayNanoseconds(reset_ns);
    Cycles::reset();
    negate_reset();
    // the reset fetch from 0 waits at Signals::put()
    // ATTENTION: with no bus cycle the save would retry forever; skip it to
    // get back to the prompt
    if (!prepareCycle()->strobe())
        return;
    _regs->save();
    regs<RegsTms320C2X>()->identify();
}

// CLKIN periods to wait for #STRB: a running CPU strobes every machine
// cycle of 4 it spends off-chip, one held in reset or IDLE never.
// ATTENTION: a run in IDLE fetches nothing, so the halt switch cannot stop
// it; only an interrupt ends IDLE.
constexpr auto strobe_clocks = 1000;
// #STRB low to the address read: the 74AHCT157 outputs follow A0-A3 only
// ns before #STRB falls, and #STRB glitches low for 8-16 ns when all
// address lines switch at once
constexpr auto strobe_settle_ns = 25;

Signals *PinsTms320C2X::prepareCycle() {
    auto s = Signals::put();
    const uint32_t start = ARM_DWT_CYCCNT;
    do {
        while (!s->getControl()) {
            if (ARM_DWT_CYCCNT - start >= strobe_clocks * clkin_max_cycles) {
                // Give up rather than wedge the board, leaving the halt
                // switch to stop the run.
                cli.println("?halt: no bus cycle");
                return s;
            }
        }
        // a real #STRB stays low for 2Q or more; a glitch is gone by now,
        // and the address has settled through the muxes
        delayNanoseconds(strobe_settle_ns);
    } while (!s->getControl());
    prof::detect = ARM_DWT_CYCCNT;
    s->getAddr();
    prof::addr = ARM_DWT_CYCCNT;
    return s;
}

// The cycle waits with #STRB low until end_cycle() raises READY.
void PinsTms320C2X::completeCycle(Signals *s) {
    if (!s->strobe())
        return;
    if (s->read()) {
        if (s->readMemory()) {
            if (s->is()) {
                const auto pa = port(s->addr);
                s->data = _devs->isSelected(pa) ? _devs->read(pa) : 0;
            } else {
                s->data = _mems->read(s->addr);
            }
        }
        s->outData();
        prof::ready = ARM_DWT_CYCCNT;
        end_cycle();
        prof::ended = ARM_DWT_CYCCNT;
        Cycles::next();
        s->inputMode();
    } else {
        delayNanoseconds(write_data_ns);
        s->getData();
        // A held ring reuses this slot, and next() clears its capture flag
        const auto store = s->writeMemory();
        Cycles::next();
        end_cycle();
        if (store) {
            if (s->is()) {
                const auto pa = port(s->addr);
                if (_devs->isSelected(pa))
                    _devs->write(pa, s->data);
            } else {
                _mems->write(s->addr, s->data);
            }
        }
    }
}

Signals *PinsTms320C2X::nextCycle(Signals *s) {
    completeCycle(s);
    return prepareCycle();
}

// A data or I/O cycle of an injected sequence: data space is the program's
// own memory, I/O belongs to the injection and never reaches the devices.
static void injected(Signals *s) {
    if (s->is())
        s->read() ? s->inject(0) : s->capture();
}

uint16_t PinsTms320C2X::injectRead(uint16_t inst) {
    uint_fast16_t cycles = 0;
    for (auto s = Signals::put();; s = nextCycle(s)) {
        if (++cycles > bound_cycles) {
            cli.println("?halt: no fetch to inject");
            return s->addr;
        }
        if (s->programRead()) {
            const auto addr = s->addr;
            nextCycle(s->inject(inst));
            return addr;
        }
        injected(s);
    }
}

// Run the injected sequence on to its |read| or write cycle in I/O space
// (port |addr|) or data space (at |addr|), feeding NOPs to the fetches;
// other data cycles, an earlier store still in the pipeline, go to memory.
uint16_t PinsTms320C2X::transfer(
        bool read, bool io, uint16_t addr, uint16_t data) {
    uint_fast16_t cycles = 0;
    for (auto s = Signals::put();; s = nextCycle(s)) {
        if (++cycles > bound_cycles) {
            cli.print("?halt: no ");
            cli.print(io ? "I/O " : "data ");
            cli.print(read ? "read at " : "write at ");
            cli.printHex(addr, 4);
            cli.print(" by ");
            cli.printHex(s->addr, 4);
            cli.println();
            return data;
        }
        if (s->programRead()) {
            s->inject(Inst::NOP);
            continue;
        }
        const auto at = s->is() ? port(s->addr) : s->addr;
        if (s->strobe() && s->read() == read && s->is() == io && at == addr) {
            if (read) {
                nextCycle(s->inject(data));
                return data;
            }
            completeCycle(s->capture());
            data = s->data;
            prepareCycle();
            return data;
        }
        injected(s);
    }
}

uint16_t PinsTms320C2X::captureWrite() {
    return transfer(false, true, 0, 0);
}

uint16_t PinsTms320C2X::captureData(uint16_t addr) {
    return transfer(false, false, addr, 0);
}

void PinsTms320C2X::injectIo(uint16_t data) {
    transfer(true, true, 0, data);
}

void PinsTms320C2X::injectData(uint16_t addr, uint16_t data) {
    transfer(true, false, addr, data);
}

uint16_t PinsTms320C2X::fetchAddr() const {
    return Signals::put()->addr;
}

// The first fetch off the sequence after a branch is its target, the words
// fetched before it being discarded; feed those NOPs.
// ATTENTION: how many a taken branch discards is unverified; a target
// equal to the next sequential fetch after them is not told apart.
uint16_t PinsTms320C2X::branchTo(uint16_t pc) {
    // a target the NOP run could reach in sequence goes by a far address
    if (static_cast<uint16_t>(pc - fetchAddr()) <= 8) {
        const auto far = static_cast<uint16_t>(fetchAddr() + 0x100);
        branchTo(far);
    }
    injectRead(Inst::B);
    uint16_t expect = injectRead(pc) + 1;
    uint_fast8_t n = 0;
    for (auto s = Signals::put();; s = nextCycle(s)) {
        if (s->programRead()) {
            if (s->addr != expect)
                return s->addr;
            if (++n > 8) {
                cli.println("?branch: no target fetch");
                return s->addr;
            }
            s->inject(Inst::NOP);
            expect++;
        } else {
            injected(s);
        }
    }
}

void PinsTms320C2X::idle() {
    auto s = Signals::put();
    if (s->programRead()) {
        s->inject(Inst::NOP);
    } else {
        injected(s);
    }
    nextCycle(s);
}

namespace {
// Follows the instruction stream through the program reads: which read
// starts an instruction, which is an operand, and which is a table
// instruction's read of program memory.
// ATTENTION: assumes a repeated table instruction's reads come with no
// fetch among them, and a single one's a fetch or so after its last word.
struct Stream {
    explicit Stream(uint16_t pc) : _expect(pc), _start(pc) {}

    /** Whether the read at |addr| is the TRAP vector's fetch. */
    bool trapped(uint16_t addr) const {
        return addr == Inst::ORG_TRAP && addr != _expect;
    }

    /** Whether the last read started an instruction. */
    bool started() const { return _started; }
    /** Whether the last read left the sequence: a branch or interrupt. */
    bool branched() const { return _branched; }
    /** Whether the last read was a table instruction's. */
    bool tableRead() const { return _tableRead; }

    /** Follow the read of |word| at |addr|; whether TRAP may replace it. */
    bool fetch(uint16_t addr, uint16_t word) {
        _started = _branched = false;
        if (_tableRead && _single && addr != _expect &&
                addr == static_cast<uint16_t>(_readAt + 1)) {
            // the read taken for a single table read was a branch target,
            // the stream going on from it
            _tableRead = false;
            _reads = 0;
            _expect = _start = _readAt;
            fetch(_readAt, _readWord);
        }
        if (addr != _expect) {
            if (_reads && !Inst::isVector(addr)) {
                _reads--;
                _readAt = addr;
                _readWord = word;
                _tableRead = true;
                return false;
            }
            // a branch, call, return or interrupt
            _start = addr;
            _repeat = false;
            _reads = 0;
            _branched = true;
        } else if (_tableRead) {
            // the table reads are over
            _reads = 0;
        }
        _tableRead = false;
        _expect = addr + 1;
        if (_fetches && --_fetches == 0)
            _reads = 0;
        if (addr != _start)
            return false;  // an operand
        _started = true;
        _start = addr + Inst::words(word);
        // the instruction after RPT stays whole: TRAP there would be the
        // one repeated
        const auto repeated = _repeat;
        _repeat = Inst::repeat(word);
        if (Inst::tableRead(word)) {
            // one read a fetch or so after the last word, or one each
            // repeat while the fetches stall
            _single = !repeated;
            _reads = repeated ? 256 : 1;
            _fetches = repeated ? 0 : Inst::words(word) + 2;
        }
        return !repeated;
    }

private:
    uint16_t _expect;
    uint16_t _start;
    uint16_t _reads = 0;
    uint16_t _readAt = 0;
    uint16_t _readWord = 0;
    uint8_t _fetches = 0;
    bool _tableRead = false;
    bool _single = false;
    bool _repeat = false;
    bool _started = false;
    bool _branched = false;
};
}  // namespace

// Feed TRAP to the instruction after the one at the pending fetch, or to
// the interrupt vector the CPU takes first, and leave the TRAP vector's
// fetch pending.
bool PinsTms320C2X::step(bool show) {
    // Cycles::reset() drops the pending fetch's slot; prepareCycle() reads
    // it back, the CPU waiting with #STRB low
    Cycles::reset();
    prepareCycle();
    _regs->restore();
    if (show) {
        Cycles::reset();
        prepareCycle();
    }
    Stream stream(fetchAddr());
    auto first = true;
    uint_fast16_t cycles = 0;
    auto trapped = false;
    for (auto s = Signals::put();; s = nextCycle(s)) {
        if (++cycles > bound_cycles) {
            cli.println("?step: no TRAP");
            break;
        }
        if (!s->programRead())
            continue;
        if (stream.trapped(s->addr)) {
            trapped = true;
            break;
        }
        if (stream.fetch(s->addr, _mems->read(s->addr))) {
            if (!first)
                s->inject(Inst::TRAP);
            first = false;
        }
    }
    if (show)
        printCycles();
    // no TRAP pushed an address if none was taken
    if (trapped) {
        regs<RegsTms320C2X>()->saveTrap();
    } else {
        _regs->save();
    }
    return true;
}

// TRAP stops the run: a break point's in memory, the program's own, or one
// the halt switch feeds to the next instruction. A fetch is served before
// the stream is followed, which then runs while the CPU ends the cycle;
// only a pending halt needs the stream's word on whether to feed TRAP.
void PinsTms320C2X::loop() {
    Stream stream(fetchAddr());
    // the halt switch, taken on the cycles the devices are serviced: it
    // polls USB through yield(), far longer than a bus cycle
    auto halt = false;
    for (auto s = Signals::put();; s = prepareCycle()) {
        if (!s->strobe()) {
            // nothing on the bus: IDLE, code on chip, or a CPU gone astray
            // ATTENTION: no interrupt is tried to bring it back on the bus
            if (haltSwitch()) {
                cli.println("?halt: no bus cycle; registers not saved");
                return;
            }
            continue;
        }
        if (s->programRead()) {
            const auto addr = s->addr;
            if (stream.trapped(addr)) {
                const auto end = Signals::put();
                {
                    Cycles::Hold hold;
                    regs<RegsTms320C2X>()->saveTrap();
                }
                Cycles::discard(end);
                prepareCycle();
                return;
            }
            const auto word = prog(addr);
            if (halt) {
                const auto trap = stream.fetch(addr, word);
                completeCycle(s->inject(trap ? Inst::TRAP : word));
            } else {
                // READY drops before the stream is followed: the next
                // cycle samples READY about 150 ns after #STRB rises, too
                // close to leave any work between raising and lowering it
                s->inject(word)->outData();
                prof::ready = ARM_DWT_CYCCNT;
                end_cycle();
                prof::ended = ARM_DWT_CYCCNT;
                s->inputMode();
                Cycles::next();
                stream.fetch(addr, word);
            }
            if (prof::on) {
                const auto after = ARM_DWT_CYCCNT;
                prof::sum[0] += prof::addr - prof::detect;
                prof::sum[1] += prof::ready - prof::addr;
                prof::sum[2] += prof::ended - prof::ready;
                prof::sum[3] += after - prof::ended;
                prof::count++;
            }
        } else {
            completeCycle(s);
        }
        if (_devs->loop() && !halt)
            halt = haltSwitch();
    }
}

void PinsTms320C2X::run() {
    _regs->restore();
    Cycles::reset();
    prepareCycle();
    saveBreakInsts();
    startRunTimer();
    loop();
    stopRunTimer();
    restoreBreakInsts();
    disassembleCycles();
}

void PinsTms320C2X::setBreakInst(uint32_t addr) const {
    _mems->put_prog(addr, Inst::TRAP);
}

void PinsTms320C2X::assertInt(uint8_t name) {
    digitalWriteFast(name == 1 ? PIN_INT1 : PIN_INT0, LOW);
}

void PinsTms320C2X::negateInt(uint8_t name) {
    digitalWriteFast(name == 1 ? PIN_INT1 : PIN_INT0, HIGH);
}

void PinsTms320C2X::setBio(bool high) {
    digitalWriteFast(PIN_BIO, high ? HIGH : LOW);
}

void PinsTms320C2X::printCycles() {
    const auto g = Signals::get();
    const auto cycles = g->diff(Signals::put());
    for (auto i = 0u; i < cycles; ++i) {
        g->next(i)->print();
        idle();
    }
}

// A program read is a fetch, a table read or a discarded prefetch alike,
// so the backtrace shows the bus cycles as they came.
// Mark the instruction starts in the ring. A branch takes effect a fetch
// after its first word, so a start fetched in that slot was a discarded
// prefetch; the TRAP that ended a run is no instruction of the program
// unless the program's own word is TRAP.
// ATTENTION: the discard slot is from B, CALL and RET on the bench; an
// interrupt's is assumed the same.
void PinsTms320C2X::markFetches() {
    const auto g = Signals::get();
    const auto cycles = g->diff(Signals::put());
    // the last read in the instruction stream
    Signals *last = nullptr;
    auto discard = [&]() {
        if (last && last->fetch())
            last->markFetch(false);
    };
    Stream *stream = nullptr;
    Stream sequence(0);
    for (auto i = 0u; i < cycles; ++i) {
        auto s = g->next(i);
        s->markFetch(false);
        if (!s->programRead())
            continue;
        if (stream == nullptr) {
            sequence = Stream(s->addr);
            stream = &sequence;
        }
        stream->fetch(s->addr, s->data);
        if (stream->branched())
            discard();
        if (stream->started())
            s->markFetch(true);
        if (!stream->tableRead())
            last = s;
    }
    // the run ended at the TRAP vector's fetch
    discard();
    for (auto i = cycles; i-- > 0;) {
        auto s = g->next(i);
        if (s->fetch()) {
            if (_mems->read(s->addr) != Inst::TRAP)
                s->markFetch(false);
            break;
        }
    }
}

const SignalsImpl *PinsTms320C2X::findBacktraceStart() {
    markFetches();
    return backtraceStartByFetchCount<Signals>(_lineLimit);
}

// Each instruction the CPU ran, disassembled from memory, with its data,
// I/O and table cycles; other program reads, prefetches and TRAPs no
// instruction stands for, as raw cycles.
void PinsTms320C2X::printBacktrace() {
    markFetches();
    const auto g = Signals::get();
    const auto cycles = g->diff(Signals::put());
    uint16_t operand = 0;
    uint16_t end = 0;
    for (auto i = 0u; i < cycles; ++i) {
        const auto s = g->next(i);
        if (s->fetch()) {
            end = _mems->disassemble(s->addr, 1);
            operand = s->addr + 1;
        } else if (s->programRead() && s->addr == operand && operand != end) {
            ++operand;
        } else {
            s->print();
        }
        idle();
    }
}

// ATTENTION: bench experiments, temporary; K 1-9 runs them while halted.
namespace {
// The working word on page 511, off-chip, as RegsTms320C2X uses it.
constexpr uint8_t X = 0x7F;
constexpr uint16_t PAGE_EXT = 0x1FF;
constexpr uint16_t EXT = (PAGE_EXT << 7) | X;
}  // namespace

void PinsTms320C2X::experiment(uint_fast8_t n) {
    cli.println();
    switch (n) {
    case 1:
        testDataBus();
        break;
    case 2:
        testSt1();
        break;
    case 3:
        testPark();
        break;
    case 4:
        testBranch();
        break;
    case 5:
        prof::reset();
        prof::on = true;
        cli.println("profile on");
        break;
    case 6: {
        static const char *const PHASE[] = {"address", "serve",
                "READY to #STRB rise", "stream"};
        const auto n = prof::count ? prof::count : 1;
        cli.print("fetches ");
        cli.printDec(prof::count);
        cli.println();
        for (auto i = 0; i < 4; i++) {
            cli.print("  ");
            cli.print(PHASE[i]);
            cli.print(" ns ");
            cli.printDec(static_cast<uint32_t>(prof::sum[i] / n * 1000 / (F_CPU / 1000000)));
            cli.println();
        }
        prof::on = false;
        break;
    }
    case 9:
        testDataBus();
        testSt1();
        testBranch();
        testPark();
        break;
    default:
        cli.println("?K 1 bus, 2 ST1, 3 park, 4 branch, 5/6 profile, 9 all");
        return;
    }
}

// Every data line both ways: LAR from and SAR to an off-chip word.
void PinsTms320C2X::testDataBus() {
    auto regs = this->regs<RegsTms320C2X>();
    const auto before = regs->snapshot();
    injectRead(Inst::LDPK(PAGE_EXT));
    uint16_t bad = 0;
    auto check = [&](uint16_t pat) {
        injectRead(Inst::LAR(0, X));
        injectData(EXT, pat);
        injectRead(Inst::SAR(0, X));
        const auto got = captureData(EXT);
        if (got != pat) {
            cli.print("  wrote ");
            cli.printHex(pat, 4);
            cli.print(" read ");
            cli.printHex(got, 4);
            cli.println();
        }
        bad |= got ^ pat;
    };
    check(0);
    check(0xFFFF);
    for (auto i = 0; i < 16; i++) {
        check(1 << i);
        check(~(1 << i));
    }
    cli.print("data bus: bad bits ");
    cli.printHex(bad, 4);
    cli.println();
    regs->restore();
    regs->save();
    cli.print("  regs after: ");
    regs->printDiff(before);
}

// ST1 bit 7 reads 1 on a C25 and is CNF1 on a C26; bit 8 reads 1 on both.
void PinsTms320C2X::testSt1() {
    auto regs = this->regs<RegsTms320C2X>();
    const auto before = regs->snapshot();
    cli.print("ST0=");
    cli.printHex(before.st0, 4);
    cli.print(" ST1=");
    cli.printHex(before.st1, 4);
    cli.println(" saved");
    injectRead(Inst::LDPK(PAGE_EXT));
    for (auto n = 0; n < 8; n++) {
        injectRead(Inst::LRLK(n));
        injectRead(EXT);
    }
    const uint16_t values[] = {
            static_cast<uint16_t>(before.st1 & ~0x0180),
            static_cast<uint16_t>(before.st1 | 0x0080),
            static_cast<uint16_t>(before.st1 | 0x0180),
    };
    for (const auto v : values) {
        injectRead(Inst::LST1(X));
        injectData(EXT, v);
        injectRead(Inst::SST1(Inst::IND));
        const auto got = captureData(EXT);
        cli.print("  LST1 ");
        cli.printHex(v, 4);
        cli.print(" SST1 ");
        cli.printHex(got, 4);
        cli.println();
    }
    regs->restore();
    regs->save();
    cli.print("  regs after: ");
    regs->printDiff(before);
}

// Park in the pending fetch, READY holding it, with a known pattern loaded.
void PinsTms320C2X::testPark() {
    auto regs = this->regs<RegsTms320C2X>();
    const auto before = regs->snapshot();
    auto pattern = before;
    pattern.acc = 0x5AA5C33C;
    pattern.p = 0x0FF0A55A;
    pattern.t = 0x9669;
    for (auto n = 0; n < 8; n++)
        pattern.ar[n] = (0x1111 * (n + 1)) ^ 0xA5A5;
    static constexpr uint32_t ms[] = {0, 1, 10, 100, 1000};
    for (const auto t : ms) {
        regs->load(pattern);
        regs->restore();
        delay(t);
        regs->save();
        cli.print("READY park ");
        cli.printDec(t);
        cli.print(" ms: ");
        regs->printDiff(pattern);
    }
    regs->load(before);
    regs->restore();
    regs->save();
}

// The fetches between a B's operand and its target, discarded prefetches.
void PinsTms320C2X::testBranch() {
    auto regs = this->regs<RegsTms320C2X>();
    const auto before = regs->snapshot();
    const auto at = fetchAddr();
    const uint16_t target = at + 0x100;
    injectRead(Inst::B);
    injectRead(target);
    cli.print("B ");
    cli.printHex(target, 4);
    cli.print(" at ");
    cli.printHex(at, 4);
    cli.print(", then fetches");
    uint_fast8_t fetches = 0;
    uint_fast16_t cycles = 0;
    for (auto s = Signals::put(); ++cycles < bound_cycles; s = nextCycle(s)) {
        if (!s->programRead()) {
            injected(s);
            continue;
        }
        cli.print(' ');
        cli.printHex(s->addr, 4);
        if (s->addr == target || ++fetches > 8)
            break;
        s->inject(Inst::NOP);
    }
    cli.println();
    regs->restore();
    regs->save();
    cli.print("  regs after: ");
    regs->printDiff(before);
}

}  // namespace tms320c2x
}  // namespace debugger

// Local Variables:
// mode: c++
// c-basic-offset: 4
// tab-width: 4
// End:
// vim: set ft=cpp et ts=4 sw=4:
