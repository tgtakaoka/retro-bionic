#include "pins_ns32016.h"
#include "debugger.h"
#include "devs_ns32016.h"
#include "digital_bus.h"
#include "inst_ns32016.h"
#include "mems_ns32016.h"
#include "regs_ns32016.h"
#include "watchdog.h"

namespace debugger {
namespace ns32016 {

// clang-format off
/**
 * NS32016 bus cycle, no address translation (datasheet 3.4, Figures 3-7,
 * 3-8 and 3-9).
 *
 *       | T4  | T1  | T2  | T3  | T3  | T4  |
 *       ________________________________________  status for this cycle
 * ST    X_____X___________________________X_____
 *             __
 * #ADS  _____/  \_______________________________  (inverted: low is on)
 *                    __________________
 * #DS   ____________/                  \________  (inverted)
 *              _____       ____________
 * AD    ------<_adr_>-----<_read data__>--------  the board drives
 *              _____ _________________________
 * AD    ------<_adr_X__write data_____________>-  the CPU drives
 *                  RDY ^     ^
 *
 * CLK runs free from the PWM: the CPU is dynamic and its clock must never
 * stop. PHI1 and PHI2 come from CLK through a cross-coupled 74ACT02.
 * AD0-AD15 carry the address only around the #ADS pulse: valid 25 ns
 * before it rises and held 15 ns after, so AD is read while #ADS is
 * polled. A16-A23, the status, #DDIN and #HBE then hold to the next T1.
 *
 * RDY rests low, so every cycle waits in T3 until it is served. RDY is
 * sampled at the end of T2 and of each T3; once raised the CPU takes read
 * data at the end of the next T3 and raises #DS at T4. RDY drops again
 * at that edge, three clocks before the next cycle's first sample, and
 * read data goes off the bus with it.
 *
 * Slave cycles to the FPU strobe #SPC, not #ADS, and ignore RDY: the
 * Teensy never sees them.
 */
// clang-format on

namespace {

// 150 MHz / 15: CLK high for 7 counts and low for 8. PHI2 falls a gate
// later than PHI1, so equal halves leave PHI1 7 ns narrower, past the
// +-5 ns the datasheet allows; the odd count in the low half evens them.
constexpr uint32_t clk_hz = 10000000;
constexpr uint32_t clk_min_hz = 4000000;  // tCp 250 ns at most
constexpr auto clk_half_min_ns = 45;      // tCp 100 ns at least
// #RST low for 64 clocks at least.
constexpr auto reset_us = 100;
// Teensy cycles: F_CPU_ACTUAL is 600 MHz.
constexpr uint32_t cycles_per_us = 600;
// The PWM counts the 150 MHz bus clock.
constexpr uint32_t cycles_per_count = 4;
// What waitCount() takes to work out its wait.
constexpr uint32_t min_counts = 8;
// A strobe comes within a few clocks of the one before.
constexpr uint32_t strobe_timeout = 20 * cycles_per_us;
// Instructions with no bus cycles run up to some hundred clocks, and an
// FPU operation longer.
constexpr uint32_t inst_timeout = 2000 * cycles_per_us;
// While running, how long without #ADS before checking for WAIT.
constexpr uint32_t idle_timeout = 100 * cycles_per_us;
// That many times over outside WAIT, the CPU is dead.
constexpr auto dead_polls = 100;
// #ADS polls while it is low: it lasts some 50 ns.
constexpr auto ads_polls = 64;
// Both are maximums from T2's start with no minimums, so #DS may fall
// long before either: write data is valid within 50 ns, and AD floats
// within 25 ns. The cycle holds in T3 meanwhile.
constexpr auto write_data_ns = 55;
constexpr auto float_ns = 30;
// Bus cycles between halt switch polls while running.
constexpr auto halt_poll_cycles = 16;
// Bound the damage: a wrong dump beats a hung debugger.
constexpr auto inject_cycles = 512;
constexpr auto trap_cycles = 64;
constexpr auto step_cycles = 1024;
// The trace trap's dispatch entry, from INTBASE.
constexpr uint32_t trc_entry = 4 * 9;

constexpr uint32_t ADS_bm = CNTL_ADS << CNTL_gp;
constexpr uint32_t DS_bm = CNTL_DS << CNTL_gp;

const uint8_t PINS_LOW[] = {
        PIN_RST,
        PIN_FRST,
        PIN_RDY,
        PIN_ASEL,
};

const uint8_t PINS_HIGH[] = {
        PIN_INT,
        PIN_NMI,
        PIN_AT,
};

const uint8_t PINS_INPUT[] = {
        PIN_ADS,
        PIN_DS,
        PIN_DDIN,
        PIN_HBE,
        PIN_PFS,
        PIN_US,
        PIN_ST0,
        PIN_ST1,
        PIN_ST2,
        PIN_ST3,
        PIN_AH0,
        PIN_AH1,
        PIN_AH2,
        PIN_AH3,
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

inline void assert_rdy() {
    digitalWriteFast(PIN_RDY, HIGH);
}

inline void negate_rdy() {
    digitalWriteFast(PIN_RDY, LOW);
}

// #NMI is taken on its falling edge: negate it once acknowledged.
void assert_nmi() {
    digitalWriteFast(PIN_NMI, LOW);
}

void negate_nmi() {
    digitalWriteFast(PIN_NMI, HIGH);
}

// Whether #DS reached |low| within the strobe timeout.
bool waitDs(bool low) {
    const auto start = ARM_DWT_CYCCNT;
    while (((GPIO9_PSR & DS_bm) == 0) != low) {
        if (ARM_DWT_CYCCNT - start >= strobe_timeout)
            return false;
    }
    return true;
}

uint8_t currentStatus() {
    return busRead(ST);
}

constexpr uint32_t uint32(uint16_t hi, uint16_t lo) {
    return (uint32_t(hi) << 16) | lo;
}

}  // namespace

PinsNs32016::PinsNs32016(bool fpu)
    : _fpu(fpu), _clock(clk_half_min_ns, clk_min_hz), _clockInput(clk_hz) {
    _mems = new MemsNs32016(fpu);
    _devs = new DevsNs32016(_mems);
    _regs = new RegsNs32016(this, mems<MemsNs32016>());
}

RegsNs32016 *PinsNs32016::regs() const {
    return Pins::regs<RegsNs32016>();
}

// Returns as the PWM reaches |target|, timed from one read of its count:
// polling for a count can step past it every period. A pin written next
// changes some 30 ns after the count. Called with interrupts masked.
inline void PinsNs32016::waitCount(uint32_t target) const {
    const uint32_t count = _clock.count();
    const auto start = ARM_DWT_CYCCNT;
    auto counts = _period + target - count;
    if (counts >= _period + min_counts)
        counts -= _period;
    while (ARM_DWT_CYCCNT - start < counts * cycles_per_count)
        ;
}

namespace {
// #PFS pulses as each instruction begins, several of them between two bus
// cycles where the queue is full, so a timer counts them: pin 0 through
// XBAR1 into QuadTimer4. PINS_INPUT has set the pad up.
void countPfs() {
    CCM_CCGR2 |= CCM_CCGR2_XBAR1(CCM_CCGR_ON);
    CCM_CCGR6 |= CCM_CCGR6_QTIMER4(CCM_CCGR_ON);
    IOMUXC_GPR_GPR6 =
            (IOMUXC_GPR_GPR6 & ~IOMUXC_GPR_GPR6_IOMUXC_XBAR_DIR_SEL_17) |
            IOMUXC_GPR_GPR6_QTIMER4_TRM0_INPUT_SEL;
    constexpr auto out = XBARA1_OUT_QTIMER4_TIMER0;
    auto sel = &XBARA1_SEL0 + out / 2;
    constexpr auto shift = (out % 2) * 8;
    *sel = (*sel & ~(0xFF << shift)) | (XBARA1_IN_IOMUX_XBAR_INOUT17 << shift);
    IOMUXC_XBAR1_IN17_SELECT_INPUT = 1;  // GPIO_AD_B0_03
    IOMUXC_SW_MUX_CTL_PAD_GPIO_AD_B0_03 = 1;
    TMR4_CTRL0 = 0;
    TMR4_SCTRL0 = TMR_SCTRL_IPS;  // falling edges
    TMR4_CSCTRL0 = 0;
    TMR4_FILT0 = 0;
    TMR4_LOAD0 = 0;
    TMR4_COMP10 = 0xFFFF;
    TMR4_CNTR0 = 0;
    TMR4_ENBL |= 1;
    TMR4_CTRL0 = TMR_CTRL_CM(1);
}
}  // namespace

inline uint16_t PinsNs32016::begun() const {
    return TMR4_CNTR0 - _begunSkip;
}

// The clock starts with both #RST low and runs from then on. They must rise
// while PHI1 is high, which is CLK's low half, and before PHI1 falls: 15 ns
// for the CPU, 10 ns for the FPU. One write raises both. The CPU then
// fetches from 0 with PSR 0, in supervisor mode with interrupts off.
void PinsNs32016::resetPins() {
    pinsMode(PINS_LOW, sizeof(PINS_LOW), OUTPUT, LOW);
    pinsMode(PINS_HIGH, sizeof(PINS_HIGH), OUTPUT, HIGH);
    pinsMode(PINS_INPUT, sizeof(PINS_INPUT), INPUT);
    countPfs();
    _int = false;
    _ints = 0;
    _clock.begin(_clockInput);
    _clock.start();
    delayMicroseconds(reset_us);

    Cycles::reset();
    noInterrupts();
    _period = _clock.period();
    waitCount(_period / 2 - 1);
    PSET(RST) = PORT_gm(RST);
    auto s = prepareCycle(strobe_timeout);
    // The CPU's from here on, to strobe the FPU with.
    pinMode(PIN_AT, INPUT_PULLUP);
    interrupts();
    if (s == nullptr || !s->fetch() || s->addr != 0) {
        cli.print("?reset: fetch ");
        if (s) {
            s->print();
        } else {
            cli.println();
        }
        return;
    }
    park(s);
    regs()->reset();
}

// The CPU waits in the parked cycle, RDY low, while the debugger works.
void PinsNs32016::park(Signals *s) {
    _parked.copyControl(s);
    interrupts();
}

Signals *PinsNs32016::resumeCycle() {
    auto s = Signals::put();
    s->clear();
    s->copyControl(&_parked);
    noInterrupts();
    return s;
}

// The next cycle the CPU strobes #ADS for, null after |timeoutCycles|
// without one. Called with interrupts masked: one taken while #ADS is
// low would lose the address.
Signals *PinsNs32016::prepareCycle(uint32_t timeoutCycles) {
    auto s = Signals::put();
    s->clear();
    const auto start = ARM_DWT_CYCCNT;
    while (GPIO9_PSR & ADS_bm) {
        if (ARM_DWT_CYCCNT - start >= timeoutCycles)
            return nullptr;
    }
    // The address may come after #ADS falls, and goes 15 ns after it rises.
    // The last read that found #ADS still low is safe; at 10 MHz there may
    // be none, and then the second read, just before the rise was seen, is.
    uint32_t gpio6 = GPIO6_PSR;
    for (auto guard = ads_polls; guard; --guard) {
        const uint32_t ad = GPIO6_PSR;
        const bool ended = GPIO9_PSR & ADS_bm;
        if (!ended || guard == ads_polls)
            gpio6 = ad;
        if (ended)
            break;
    }
    s->getAddr(gpio6);
    s->getControl();
    // At least four clocks part a non-sequential fetch from the #PFS
    // before it and the one after.
    s->setBegun(begun());
    return s;
}

Signals *PinsNs32016::prepareCycle() {
    return prepareCycle(inst_timeout);
}

// The data of |s|, which the CPU then holds in T3: put on the bus for a
// read, taken off it and stored for a write.
void PinsNs32016::serveCycle(Signals *s) {
    waitDs(true);
    if (s->read()) {
        serveRead(s);
        delayNanoseconds(float_ns);
        s->outData();
    } else {
        delayNanoseconds(write_data_ns);
        s->getData();
        storeWrite(s);
    }
}

// Ends the served cycle and captures the next, null after |timeoutCycles|
// without one, leaving interrupts masked. #ADS can fall a clock after #DS
// rises and stays low for half a clock, so all the bookkeeping comes
// before RDY. RDY drops the moment #DS rises, three clocks before the next
// cycle samples it, and read data goes off the bus before its address.
Signals *PinsNs32016::nextCycle(uint32_t timeoutCycles) {
    const auto oldest = Signals::get();
    if (oldest->fetch()) {
        _lostAddr = oldest->addr;
        _lostBegun = oldest->begun();
    }
    Cycles::next();
    noInterrupts();
    const uint32_t input = GPIO6_GDIR & ~PORT_gm(AD);
    // RDY holds still from 15 ns before PHI2 falls to 5 ns after PHI1
    // does, which leaves it CLK's high half to change in.
    driveInt();
    waitCount(_period - 1);
    assert_rdy();
    const auto ended = waitDs(false);
    negate_rdy();
    GPIO6_GDIR = input;
    const auto s = prepareCycle(timeoutCycles);
    if (!ended) {
        interrupts();
        cli.println("?bus: #DS stuck low");
        noInterrupts();
    }
    return s;
}

Signals *PinsNs32016::nextCycle() {
    return nextCycle(inst_timeout);
}

// Memory, the ACIA, or an acknowledge's byte on AD0-AD7: 0 is NVI's
// vector, ignored for NMI, and a non-negative byte for an end of
// interrupt, so no cascade follows. A read gets the whole aligned word;
// the CPU takes the lanes it enabled.
void PinsNs32016::serveRead(Signals *s) {
    if (!s->readMemory())
        return;
    if (s->intAck() || s->eoi()) {
        s->data = 0;
    } else if (disk()->isSelected(s->addr)) {
        s->data = uint16(disk()->read(s->addr | 1), disk()->read(s->addr & ~1));
    } else if (_devs->isSelected(s->addr)) {
        const uint16_t v = _devs->read(s->addr) & 0xFF;
        s->data = v | (v << 8);
    } else {
        s->data = mems<MemsNs32016>()->read_bus(s->addr);
    }
}

void PinsNs32016::storeWrite(Signals *s) {
    if (!s->writeMemory() || !s->memory())
        return;
    const auto mems = this->mems<MemsNs32016>();
    if (disk()->isSelected(s->addr)) {
        // The CPU waits: the card may take its time, and interrupts.
        interrupts();
        if (s->lowLane())
            disk()->write(s->addr, lo(s->data));
        if (s->highLane())
            disk()->write(s->addr | 1, hi(s->data));
        noInterrupts();
    } else if (_devs->isSelected(s->addr)) {
        _devs->write(s->addr, s->lowLane() ? lo(s->data) : hi(s->data));
    } else if (s->wordAccess()) {
        mems->write_bus(s->addr, s->data);
    } else if (s->lowLane()) {
        mems->write_byte(s->addr, lo(s->data));
    } else {
        mems->write_byte(s->addr, hi(s->data));
    }
}

uint_fast8_t PinsNs32016::execute(const uint8_t *inst, uint_fast8_t len,
        uint8_t *buf, uint_fast8_t max, uint32_t &org, uint32_t exit,
        const Keyed *keys, uint_fast8_t nkeys) {
    const auto base = org;
    const auto byteAt = [inst, len, base](uint32_t a) -> uint16_t {
        const uint32_t off = a - base;
        return off < len ? inst[off] : InstNs32016::NOP;
    };
    uint_fast8_t cap = 0;
    auto s = resumeCycle();
    for (auto guard = inject_cycles; s && guard; --guard) {
        // The parked cycle is a fetch of |org|; any later non-sequential
        // fetch of |exit| ends the sequence.
        if (guard != inject_cycles && s->fetch() && (s->addr ^ exit) <= 1) {
            park(s);
            org = exit;
            return cap;
        }
        const uint32_t a = s->addr & ~1;
        if (s->read()) {
            uint16_t word = 0;
            if (s->fetching()) {
                word = byteAt(a) | (byteAt(a + 1) << 8);
            } else {
                for (uint_fast8_t i = 0; i < nkeys; ++i) {
                    if (keys[i].addr == a) {
                        word = keys[i].data;
                        break;
                    }
                }
            }
            s->inject(word);
        } else {
            s->capture();
        }
        serveCycle(s);
        if (s->write() && buf) {
            if (s->lowLane() && cap < max)
                buf[cap++] = lo(s->data);
            if (s->highLane() && cap < max)
                buf[cap++] = hi(s->data);
        }
        s = nextCycle();
    }
    if (s)
        park(s);
    interrupts();
    cli.println("?inject: no exit");
    return cap;
}

void PinsNs32016::execInst(const uint8_t *inst, uint_fast8_t len,
        uint32_t &org, uint32_t exit, const Keyed *keys, uint_fast8_t nkeys) {
    execute(inst, len, nullptr, 0, org, exit, keys, nkeys);
}

uint_fast8_t PinsNs32016::captureWrites(const uint8_t *inst, uint_fast8_t len,
        uint8_t *buf, uint_fast8_t max, uint32_t &org, uint32_t exit,
        const Keyed *keys, uint_fast8_t nkeys) {
    return execute(inst, len, buf, max, org, exit, keys, nkeys);
}

namespace {
// A word read the CPU does for itself, not a fetch.
bool dataRead(const Signals *s) {
    return s->memory() && s->read() && !s->fetching();
}

// The cycle before |s| but for fetches, which run ahead at any time; null
// at the ring's oldest.
const Signals *prevData(const Signals *s) {
    while (s && s != Signals::get()) {
        s = s->prev();
        if (!s->fetching())
            return s;
    }
    return nullptr;
}
}  // namespace

// Whether |s| starts to read the program base of a trap or interrupt
// entry. The CPU pushes the PSR, reads the dispatch entry (MOD low, offset
// high), the program base at MOD+8 and SB at MOD, fetches the handler, and
// only then pushes MOD and the return PC. No INTBASE needed: the program
// may have moved it. CXP reads a link entry the same way, but after its
// link base, not a push.
// ATTENTION: a CXPD right after a word write may be taken for a trap.
bool PinsNs32016::trapEntry(const Signals *s, Entry &entry) const {
    if (!dataRead(s))
        return false;
    const auto offset = prevData(s);
    if (offset == nullptr || !dataRead(offset) || !offset->wordAccess())
        return false;
    const auto mod = prevData(offset);
    if (mod == nullptr || !dataRead(mod) || !mod->wordAccess())
        return false;
    if (offset->addr != mod->addr + 2 || s->addr != mod->data + 8u)
        return false;
    const auto push = prevData(mod);
    if (push == nullptr || push->read() || !push->memory() || !push->wordAccess())
        return false;
    entry.push = push;
    entry.dispatch = mod->addr;
    entry.mod = mod->data;
    entry.offset = offset->data;
    const auto ack = prevData(push);
    entry.ack = (ack && ack->intAck()) ? ack : nullptr;
    return true;
}

// |s| reads a trap's program base, after |entry|. It is answered so the
// handler lands on the park, which is BR to itself, the MOD and return PC
// pushes below the PSR are stored as the trap does, and the CPU parks on
// the next fetch there once they are; the ring drops the trap. |frame|
// gets the program's PC, MOD and PSR.
bool PinsNs32016::takeTrap(Signals *s, const Entry &entry, Frame &frame) {
    // SVC and the like leave PSR I set: an interrupt would be taken before
    // the park's first fetch, off its base. Off until the program goes on.
    _inTrap = true;
    const uint16_t psr = entry.push->data;
    const uint32_t psrAt = entry.push->addr & ~1;
    const uint32_t baseAt = entry.mod + 8;
    const auto mems = this->mems<MemsNs32016>();
    _handler = mems->read32(baseAt) + entry.offset;
    const uint32_t base = InstNs32016::PARK_PC - entry.offset;
    const auto from = entry.ack ? entry.ack : entry.push;
    _begunEnd = from->begun();
    const auto baseByte = [base, baseAt, mems](uint32_t a) -> uint8_t {
        const uint32_t off = a - baseAt;
        return off < 4 ? base >> (8 * off) : mems->read(a);
    };
    constexpr auto park_pc = InstNs32016::PARK_PC;
    uint16_t mod = 0, pcLo = 0, pcHi = 0;
    uint_fast8_t pushes = 0;
    for (auto guard = trap_cycles; s && guard; --guard) {
        const uint32_t a = s->addr & ~1;
        if (s->read()) {
            if (s->fetching()) {
                if (s->fetch() && a == park_pc && pushes >= 3) {
                    park(s);
                    Cycles::discard(from);
                    frame = Frame{uint32(pcHi, pcLo), mod, psr};
                    return true;
                }
                s->inject(a == park_pc ? InstNs32016::BR : uint16(
                                  InstNs32016::NOP, InstNs32016::NOP));
            } else if (a + 1 - baseAt < 5) {
                // A module descriptor at an odd address takes three reads.
                s->inject(uint16(baseByte(a + 1), baseByte(a)));
            }
        }
        serveCycle(s);
        if (s->write()) {
            if (a == psrAt - 2) {
                mod = s->data;
                ++pushes;
            } else if (a == psrAt - 6) {
                pcLo = s->data;
                ++pushes;
            } else if (a == psrAt - 4) {
                pcHi = s->data;
                ++pushes;
            }
        }
        s = nextCycle();
    }
    if (s)
        park(s);
    interrupts();
    cli.println("?trap: no park");
    return false;
}

// Parked at a trap's handler: on into the program's own, as the trap
// would have gone. MOD and SB are already the handler's.
void PinsNs32016::forwardTrap() {
    uint8_t jump[6] = {0x7F, 0xAA};  // JUMP @handler
    const uint32_t d = 0xC0000000 | _handler;
    jump[2] = d >> 24;
    jump[3] = d >> 16;
    jump[4] = d >> 8;
    jump[5] = d;
    uint32_t org = InstNs32016::PARK_PC;
    Cycles::Hold hold;
    execInst(jump, sizeof(jump), org, _handler);
    _begunSkip += _parked.begun() - _begunEnd;
    _parked.setBegun(_begunEnd);
}

// Takes #NMI on |s|, a prepared cycle, or on a CPU idle in WAIT: the
// program runs to the end of its instruction, then the acknowledge, the
// PSR push and the dispatch. A trap the program takes first, a BPT, stops
// it there; the program's own interrupts run on.
bool PinsNs32016::suspend(Signals *s) {
    noInterrupts();
    _nmiPending = true;
    assert_nmi();
    if (s == nullptr)
        s = prepareCycle();
    for (auto guard = step_cycles; s && guard; --guard) {
        Entry entry;
        if (trapEntry(s, entry) && (entry.ack == nullptr || nmiAck(entry.ack))) {
            negate_nmi();
            if (entry.ack)
                _nmiPending = false;
            Frame frame;
            if (!takeTrap(s, entry, frame))
                return false;
            regs()->parkInTrap(frame.pc, frame.mod, frame.psr);
            return true;
        }
        if (s->intAck() && nmiAck(s))
            negate_nmi();
        serveCycle(s);
        s = nextCycle();
    }
    negate_nmi();
    interrupts();
    cli.println("?halt: no NMI acknowledge");
    return false;
}

// NMI's acknowledge reads FFFF00, INT's FFFE00 (datasheet Table 3-3).
bool PinsNs32016::nmiAck(const Signals *ack) const {
    return (ack->addr & ~0xFF) == 0xFFFF00;
}

bool PinsNs32016::step(bool show) {
    const auto regs = this->regs();
    const auto pc = regs->nextIp();
    const auto inst = _mems->read(pc);
    // WAIT stops for an interrupt; stepping it would hang.
    if (inst == InstNs32016::WAIT)
        return false;
    // RETT and RETI end in a trace trap only if the PSR they pop has P.
    auto popping = inst == InstNs32016::RETT || inst == InstNs32016::RETI;
    const auto psrAt = regs->poppedPsrAt();
    // SPR stores the PSR with the debugger's T, and P.
    const auto hiInst = _mems->read(pc + 1);
    const auto storing = InstNs32016::storesPsr(inst, hiInst) &&
                         (regs->psr() & InstNs32016::PSR_T) == 0;
    const auto dest = InstNs32016::dest(hiInst);
    const uint16_t traceBits = InstNs32016::traceBits(inst);
    auto written = 0;
    uint32_t destAt = 0;
    const auto trcAt = (regs->intbase() + trc_entry) & InstNs32016::ADDR_MASK;
    Cycles::reset();
    regs->restore(true);
    if (show)
        Cycles::reset();
    _inTrap = false;
    // The trace trap, or whatever the instruction took first.
    auto s = resumeCycle();
    for (auto guard = step_cycles; s && guard; --guard) {
        Entry entry;
        if (trapEntry(s, entry)) {
            const auto pushedAt = entry.push->addr;
            // SVC and the like return to themselves, and go to the
            // program's handler; an LPRD INTBASE moves the trace trap's
            // entry, but goes on.
            const auto trapped = entry.ack == nullptr && inst != InstNs32016::BPT &&
                                 entry.dispatch != trcAt;
            Frame frame;
            if (!takeTrap(s, entry, frame))
                return false;
            regs->parkInTrap(frame.pc, frame.mod, frame.psr);
            if (show)
                printCycles();
            if (trapped && frame.pc == pc) {
                forwardTrap();
                regs->enterHandler(_handler);
                // The frame's PSR without the debugger's T. The handler's
                // has I as it was, which save() clears.
                const auto psr = regs->psr();
                mems<MemsNs32016>()->write_bus(pushedAt, psr);
                regs->save();
                regs->setPsr(psr & ~InstNs32016::PSR_TRAP);
                return true;
            }
            regs->save();
            if (storing && dest < 8 && frame.pc != pc)
                regs->clearBits(dest, traceBits);
            return true;
        }
        if (popping && dataRead(s) && s->addr == psrAt) {
            popping = false;
            const auto psr = mems<MemsNs32016>()->read_bus(psrAt);
            regs->setPsr(psr);
            s->inject(psr | InstNs32016::PSR_T | InstNs32016::PSR_P);
        }
        serveCycle(s);
        if (storing && dest >= 8 && s->write() && s->memory() &&
                !_devs->isSelected(s->addr)) {
            // The first byte written is the PSR's low one.
            if (written == 0)
                destAt = s->addr;
            for (auto a = s->addr; written < 2 && a == destAt + written; ++a) {
                _mems->write_byte(a, _mems->read(a) & ~(traceBits >> (8 * written)));
                ++written;
                if (!s->wordAccess())
                    break;
            }
        }
        s = nextCycle();
    }
    interrupts();
    cli.println("?step: no trace trap");
    return false;
}

// Runs until a BPT, the halt switch, or an NMI left pending by an earlier
// halt. Other traps and the program's interrupts go to the program's
// handlers. Returns whether the CPU parked in a debugger trap.
bool PinsNs32016::loop() {
    _inTrap = false;
    auto s = resumeCycle();
    for (uint_fast8_t n = 0;; ++n) {
        Entry entry;
        if (trapEntry(s, entry)) {
            const auto nmi = entry.ack && _nmiPending && nmiAck(entry.ack);
            if (entry.ack == nullptr || nmi) {
                Frame frame;
                if (!takeTrap(s, entry, frame))
                    return false;
                if (nmi || _mems->read(frame.pc) == InstNs32016::BPT) {
                    _nmiPending = false;
                    // A breakpoint's BPT is not the program's.
                    if (!nmi && isBreakPoint(frame.pc))
                        --_begunEnd;
                    regs()->parkInTrap(frame.pc, frame.mod, frame.psr);
                    return true;
                }
                forwardTrap();
                _inTrap = false;
                s = resumeCycle();
                continue;
            }
        }
        // The CPU waits in this cycle: safe to take interrupts.
        if ((n % halt_poll_cycles) == 0) {
            interrupts();
            _devs->loop();
            if (haltSwitch())
                return suspend(s);
        }
        serveCycle(s);
        s = nextCycle(idle_timeout);
        for (auto polls = 0; s == nullptr; ++polls) {
            // Only in WAIT can no cycle start while interrupts run: an
            // instruction without bus cycles, or one waiting for the FPU,
            // may strobe #ADS any time.
            if (currentStatus() == ST_WAIT) {
                // These polls tick too seldom to keep the watchdog off.
                Watchdog::feed();
                interrupts();
                if (haltSwitch())
                    return suspend(nullptr);
                _devs->loop();
                noInterrupts();
                driveInt();
                polls = 0;
            } else if (polls >= dead_polls) {
                interrupts();
                cli.println("?run: no bus cycle");
                return false;
            }
            s = prepareCycle(idle_timeout);
        }
    }
}

void PinsNs32016::run() {
    const auto regs = this->regs();
    // A BPT returns to itself: step off a breakpoint before planting it.
    if (isBreakPoint(regs->nextIp()) && !step(false))
        return;
    regs->restore(false);
    Cycles::reset();
    saveBreakInsts();
    startRunTimer();
    const auto stopped = loop();
    stopRunTimer();
    restoreBreakInsts();
    if (!stopped)
        _begunEnd = begun();
    settleBegun();
    if (stopped) {
        Cycles::Hold hold;
        _regs->save();
    }
    disassembleCycles();
}

void PinsNs32016::setBreakInst(uint32_t addr) const {
    _mems->put_prog(addr, InstNs32016::BPT);
}

// A rate the CPU takes, as an odd count of the bus clock, from the next
// reset: retuning the running clock of a dynamic CPU could cut a pulse.
bool PinsNs32016::setClockInput(uint32_t hz) {
    if (hz == 0)
        return false;
    uint32_t div = (F_BUS_ACTUAL + hz / 2) / hz;
    div |= 1;
    const uint32_t rate = F_BUS_ACTUAL / div;
    if (rate < clk_min_hz ||
            uint64_t(div / 2) * 1000000000 < uint64_t(clk_half_min_ns) * F_BUS_ACTUAL)
        return false;
    _clockInput = rate;
    return true;
}

// #INT is level-sensitive; with CFG.I clear it takes vector 0.
// A CPU idle in WAIT acknowledges it at once, so the pin only goes low
// with interrupts masked and the next cycle about to be captured.
// The devices share the line: it stays low until the last one lets go.
void PinsNs32016::assertInt(uint8_t name) {
    _ints |= 1UL << (name & 31);
    _int = true;
}

void PinsNs32016::negateInt(uint8_t name) {
    _ints &= ~(1UL << (name & 31));
    _int = _ints != 0;
    driveInt();
}

inline void PinsNs32016::driveInt() const {
    digitalWriteFast(PIN_INT, _int && !_inTrap ? LOW : HIGH);
}

void PinsNs32016::printCycles() {
    const auto g = Signals::get();
    const auto cycles = g->diff(Signals::put());
    for (auto i = 0u; i < cycles; ++i)
        g->next(i)->print();
}

// The #PFS of the instruction the run stopped before can come as early as
// the last transfer of the one before it: that cycle is not its.
void PinsNs32016::settleBegun() const {
    auto s = Signals::put();
    while (s != Signals::get()) {
        s = s->prev();
        if (int16_t(_begunEnd - s->begun()) >= 0)
            break;
        s->setBegun(_begunEnd);
    }
}

// Back to the non-sequential fetch that starts the stretch of code the
// |_lineLimit|th last instruction is in, or to the ring's oldest cycle.
const SignalsImpl *PinsNs32016::findBacktraceStart() {
    const Signals *s = Signals::put();
    uint32_t total = 0;
    auto end = _begunEnd;
    while (s != Signals::get()) {
        s = s->prev();
        total += uint16_t(end - s->begun());
        end = s->begun();
        if (s->fetch() && total >= _lineLimit) {
            _hidden = total - _lineLimit;
            return s;
        }
    }
    if (total > _lineLimit)
        _hidden = total - _lineLimit;
    return s;
}

// Every instruction begun, decoded on from each non-sequential fetch, with
// its data cycles after it; the fetches too when verbose. A branch's or a
// call's last cycles come after the fetch of its target, but before the
// target's own #PFS. A ring that begins within such a stretch is decoded
// from the stretch's lost start.
void PinsNs32016::printBacktrace() {
    const auto mems = this->mems<MemsNs32016>();
    const auto verbose = Debugger.verbose();
    auto shown = _hidden == 0;
    const auto g = Signals::get();
    auto count = g->begun();
    uint32_t pc = _lostAddr;
    const auto skip = [&]() {
        const auto len = mems->insnLength(pc);
        pc += len ? len : 1;
    };
    if (!g->fetch()) {
        for (uint16_t n = count - _lostBegun; n; --n)
            skip();
    }
    uint32_t due = 0;  // begun, not yet shown
    const auto advance = [&]() {
        for (; due; --due) {
            shown = _hidden == 0;
            if (shown) {
                pc = mems->disassemble(pc, 1);
            } else {
                --_hidden;
                skip();
            }
        }
    };
    const auto cycles = g->diff(Signals::put());
    for (auto i = 0u; i < cycles; ++i) {
        const auto s = g->next(i);
        due += uint16_t(s->begun() - count);
        count = s->begun();
        if (!s->fetching() || s->fetch())
            advance();
        if (s->fetch())
            pc = s->addr;
        if (shown && (!s->fetching() || verbose))
            s->print();
    }
    due += uint16_t(_begunEnd - count);
    advance();
    _hidden = 0;
}

}  // namespace ns32016
}  // namespace debugger

// Local Variables:
// mode: c++
// c-basic-offset: 4
// tab-width: 4
// End:
// vim: set ft=cpp et ts=4 sw=4:
