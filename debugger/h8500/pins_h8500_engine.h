#ifndef __PINS_H8500_ENGINE_H__
#define __PINS_H8500_ENGINE_H__

// The bus cycle code of PinsH8500Engine, instantiated by each chip's pins.

#include "debugger.h"
#include "devs_h8500.h"
#include "digital_bus.h"
#include "inst_h8500.h"
#include "mems_h8500.h"
#include "pins_h8500.h"
#include "regs_h8500.h"

namespace debugger {
namespace h8500 {

// clang-format off
/**
 * H8/500 external access cycle (H8/510 and H8/536 Hardware Manuals 3.7.6
 * and 7.3). The system clock ø is EXTAL/2, one state a ø period:
 *
 *               T1      T2      Tw      T3      T1
 *            ___     ___     ___     ___     ___
 *     ø   __/   \___/   \___/   \___/   \___/   \__
 *         ______                          ________
 *    #AS        \________________________/
 *    #RD        \________________________/
 *    A0-A23 ---<       address              >-----
 *    D0-D15 ----------------------< read  >-------
 *         ______________                  ________
 *  #HWR/#LWR            \________________/
 *                           ^       ^
 *                           #WAIT sampled
 *
 * #AS and #RD assert in T1 and the address holds through T3; the write
 * strobes assert in T2 with the data. In the pin wait mode #WAIT is
 * sampled at the ø rise of T2 and of every Tw, and inserts Tw while it is
 * low. The on-chip RAM and register field are accessed with #AS, #RD and
 * #WR high, so they never show here.
 *
 * Reset leaves 3 programmed waits in every external cycle and the #WAIT
 * pin a port: until the setup sequence selects the pin wait mode, every
 * cycle must be served within T3. EXTAL runs free from FlexPWM3: the
 * chips are dynamic, ø no slower than 2000ns. #WAIT stays asserted, so
 * every cycle waits in Tw once the setup has run, and is negated only
 * until #AS negates at the end of T3.
 */
// clang-format on

// The EXTAL rate reset runs at: ø 2 MHz, slow enough to serve the cycles
// reset leaves unheld, which EXTAL 16 MHz is not. Once the setup holds
// every cycle with #WAIT, EXTAL steps up to the run's rate.
constexpr uint32_t reset_clock_hz = 4000000;
// The run's EXTAL rate unless K sets another: 18.75 MHz, ø 9.38 MHz, the
// fastest the FlexPWM makes within the chips' 20 MHz.
constexpr uint32_t clock_input_hz = 18750000;
// EXTAL's high and low times at least this: half the 50ns EXTAL period
// that the 100ns tcyc minimum makes.
constexpr auto extal_half_min_ns = 25;
// #RES low this long resets: 520 tcyc for the H8/536's tRESW2, at the
// slowest ø, and more.
constexpr auto reset_us = 10000;
// #RES rises within this many EXTAL clocks of its release: only the
// pull-up drives it.
constexpr auto reset_release_clocks = 64;
// No #AS for this many EXTAL clocks: the CPU sleeps or runs from on-chip
// memory. Long enough to clear DIVXU with an external operand.
constexpr auto halt_clocks = 4096;
// EXTAL clocks between polls of a CPU already stopped: short enough to
// service the devices and the halt switch often.
constexpr auto wait_poll_clocks = 64;
// EXTAL clocks the parked cycle must stay held after the setup: well past
// the three programmed waits a cycle ends after without #WAIT.
constexpr auto hold_check_clocks = 64;
// #WAIT's setup to the ø rise that samples it (tWTS).
constexpr auto wait_setup_ns = 40;
// EXTAL clocks a cycle takes, at most, to show its strobes, and to end
// once #WAIT is negated: T2, three programmed Tw, T3 and slack.
constexpr auto strobe_clocks = 16;
// Bus cycles allowed for an NMI to be taken; generous.
constexpr auto nmi_ack_cycles = 1024;
// Cycles before an exception's vector read that may hold its frame: SR,
// CP and PC, six bytes written a byte at a time on the H8/536, and the
// prefetches between.
constexpr auto frame_lookback = 16;
// ATTENTION: the prefetch past an injected sequence's last byte is fed
// NOPs, up to this far; how far the CPU fetches ahead is unverified (the
// Programming Manual counts one word per fetch cycle, 2.6.4).
constexpr auto prefetch_bytes = 4;
// NOPs fed at the park origin until a pending NMI is taken: a few
// instructions' worth.
constexpr auto nmi_nop_bytes = 16;

// #RES is open drain on the H8/536, whose watchdog may drive it (RSTOE).
// Drive it low or let the pull-up have it.
inline void assert_reset() {
    pinMode(PIN_RES, OUTPUT);
    digitalWriteFast(PIN_RES, LOW);
}

inline void release_reset() {
    pinMode(PIN_RES, INPUT_PULLUP);
}

inline void assert_wait() {
    digitalWriteFast(PIN_WAIT, LOW);
}

inline void negate_wait() {
    digitalWriteFast(PIN_WAIT, HIGH);
}

// #AS's rise, latched in its GPIO's interrupt status with the interrupt
// masked: between two cycles #AS is high for barely a ø period, too short
// to be sure of by polling.
extern volatile uint32_t *as_isr;
extern uint32_t as_mask;

void latch_as_rise();

inline void clear_as_rise() {
    *as_isr = as_mask;
}

inline bool as_rose() {
    return (*as_isr & as_mask) != 0;
}

// NMI takes its falling edge, NMIEG cleared at reset; it is held low until
// its vector read.
inline void assert_nmi() {
    digitalWriteFast(PIN_NMI, LOW);
}

inline void negate_nmi() {
    digitalWriteFast(PIN_NMI, HIGH);
}

// The byte at |addr| of |inst| placed at |org|. Outside the window it is
// a NOP, so a prefetch past the end runs nothing.
inline uint8_t instByte(
        const uint8_t *inst, uint_fast8_t len, uint32_t org, uint32_t addr) {
    const auto off = addr - org;
    if (addr >= org && off < len)
        return inst[off];
    return InstH8500::NOP;
}

// How an instruction passes control on, decoded from its bytes.
enum Flow : uint8_t {
    FLOW_NEXT,
    // A direct target, or the next instruction if not taken.
    FLOW_BRANCH,
    // The target is the last word read: a return, RTE, or a trap's vector.
    FLOW_POP,
    // The target is in a register.
    FLOW_INDIRECT,
    // Pops registers: its sequential reads are no fetch run.
    FLOW_LDM,
};

Flow flowOf(const uint8_t *code, uint32_t addr, uint_fast8_t len,
        uint32_t &target);

constexpr auto max_insn = 8;

template <typename S>
void PinsH8500Engine<S>::resetPins() {
    static constexpr uint8_t PINS_LOW[] = {
            PIN_WAIT,
            PIN_ASEL0,
    };
    static constexpr uint8_t PINS_HIGH[] = {
            PIN_NMI,
            PIN_IRQ0,
    };
    static constexpr uint8_t PINS_INPUT[] = {
            PIN_AS,
            PIN_RD,
            PIN_HWR,
            PIN_PHI,
            PIN_AM0,
            PIN_AM1,
            PIN_AM2,
            PIN_AM3,
            PIN_AH0,
            PIN_AH1,
            PIN_AH2,
            PIN_AH3,
    };
    pinsMode(PINS_LOW, sizeof(PINS_LOW), OUTPUT, LOW);
    pinsMode(PINS_HIGH, sizeof(PINS_HIGH), OUTPUT, HIGH);
    pinsMode(PINS_INPUT, sizeof(PINS_INPUT), INPUT);
    resetBusPins();
    latch_as_rise();
    assert_reset();
    // The clock runs from here on; nothing stops it.
    _clock.begin(reset_clock_hz);
    _clockCycles = F_CPU / reset_clock_hz;
    _clock.start();
    delayMicroseconds(reset_us);

    Cycles::reset();
    // No cycle can wait for the Teensy until the setup selects the pin
    // wait mode: a USB interrupt in one would let it end unserved.
    noInterrupts();
    release_reset();
    for (auto n = 0; digitalReadFast(PIN_RES) == LOW; ++n) {
        if (n >= reset_release_clocks) {
            interrupts();
            cli.println("?reset: #RES stuck low");
            return;
        }
        delayNanoseconds(1000000000 / reset_clock_hz);
    }

    // The reset vector: CP in the low byte of the word at H'0000, then PC
    // (Hardware Manual Figure 4-2).
    const auto s = prepareCycle();
    // Anything but a read at H'0000 means the board is not what the
    // driver assumes.
    if (s->halt() || !s->read() || s->addr != InstH8500::VEC_RESET) {
        interrupts();
        cli.print("?reset: first cycle ");
        s->print();
        return;
    }
    static constexpr uint8_t VECTOR[] = {
            0,
            uint8_t(InstH8500::ORG_PARK >> 16),  // CP
            uint8_t(InstH8500::ORG_PARK >> 8),
            uint8_t(InstH8500::ORG_PARK),  // PC
    };
    uint32_t org = InstH8500::VEC_RESET;
    execInst(VECTOR, sizeof(VECTOR), org, InstH8500::ORG_PARK);
    if (_cutShort) {
        interrupts();
        cli.println("?reset: no fetch from the reset vector");
        printCycles();
        return;
    }
    _regs->setIp(org);
    const auto setup = setupBus();
    if (setup) {
        const uint32_t start = ARM_DWT_CYCCNT;
        while (ARM_DWT_CYCCNT - start < hold_check_clocks * _clockCycles)
            ;
    }
    Signals probe;
    const auto held = probe.getControl();
    interrupts();
    if (!setup) {
        cli.println("?reset: setup sequence cut short");
        printCycles();
        return;
    }
    if (!held) {
        cli.println("?reset: #WAIT not holding the parked cycle");
        printCycles();
        return;
    }
    // Every cycle waits for the Teensy from here on.
    setClockInput(_clockInput);
    _regs->save();
    _regs->reset();
}

template <typename S>
S *PinsH8500Engine<S>::prepareCycle() {
    return prepareCycle(halt_clocks);
}

// Wait for #AS and read the address, then for a strobe: #RD asserts with
// #AS, the write strobes in T2.
template <typename S>
S *PinsH8500Engine<S>::prepareCycle(uint_fast16_t clocks) {
    auto s = Signals::put();
    s->clearMark();  // Cycles::next() keeps the slot's old mark
    const uint32_t start = ARM_DWT_CYCCNT;
    const uint32_t limit = clocks * _clockCycles;
    while (!s->getControl()) {
        if (ARM_DWT_CYCCNT - start >= limit) {
            s->markHalt();
            return s;
        }
    }
    s->getAddr();
    // Past the glitch #AS can show as it falls; the cycle still open.
    clear_as_rise();
    const uint32_t from = ARM_DWT_CYCCNT;
    const uint32_t strobe = strobe_clocks * _clockCycles;
    while (!s->getStrobes()) {
        // #AS ends with no strobe: an H8/510 refresh cycle, which moves
        // no data and is not recorded.
        if ((s->strobes() & Signals::AS) != 0)
            return prepareCycle(clocks);
        if (ARM_DWT_CYCCNT - from >= strobe)
            break;
    }
    return s;
}

// Let the parked CPU go. The address is the caller's to give: the ring is
// a log that reset and discard rewrite. The parked cycle still drives its
// strobes.
template <typename S>
S *PinsH8500Engine<S>::resumeCycle(uint32_t addr) {
    auto s = Signals::put();
    s->clearMark();
    s->getControl();
    s->getAddr();
    clear_as_rise();
    s->getStrobes();
    s->addr = wrap(addr);
    return s;
}

// The CPU waits in Tw: serve the cycle, then negate #WAIT until #AS
// negates at the end of T3 and assert it again, well before the next
// cycle's T2 rise. The address bus is not multiplexed, so read data goes
// out at once. Masked: a USB interrupt here would let the next cycle
// through unserved.
template <typename S>
S *PinsH8500Engine<S>::completeCycle(Signals *s) {
    if (s->halt()) {
        // Nothing moves; not recorded, so s->prev() stays the previous
        // real cycle.
        s->inputMode();
        return s;
    }
    if (s->read()) {
        serveRead(s);
        s->stageData();
        s->driveData();
    } else if (s->write()) {
        // ATTENTION: write data is read as soon as a write strobe shows;
        // both come in T2, the data held through the Tw.
        s->getData();
        storeWrite(s);
    }
    const uint32_t limit = strobe_clocks * _clockCycles;
    // Left masked if it was: the reset serves its unheld cycles with
    // interrupts off throughout.
    uint32_t primask;
    __asm__ volatile("mrs %0, primask" : "=r"(primask));
    noInterrupts();
    negate_wait();
    const uint32_t start = ARM_DWT_CYCCNT;
    // Both ø edges past the setup: whichever samples #WAIT has found it
    // negated and ended the Tw. T3 samples it no more: assert it again
    // at once, so the next cycle's T2 sample finds it however long the
    // rest here takes; from the end of T3, a fast ø leaves too little.
    delayNanoseconds(wait_setup_ns);
    const auto phi = digitalReadFast(PIN_PHI);
    while (digitalReadFast(PIN_PHI) == phi) {
        if (ARM_DWT_CYCCNT - start >= limit)
            break;
    }
    while (digitalReadFast(PIN_PHI) != phi) {
        if (ARM_DWT_CYCCNT - start >= limit)
            break;
    }
    assert_wait();
    // #AS and #RD rise together at the end of T3, and #AS falls again
    // soon after: wait for the latched rise, then turn the bus around.
    // The read data is latched at the T3 fall, before #RD negates.
    while (!as_rose()) {
        if (ARM_DWT_CYCCNT - start >= limit)
            break;
    }
    if (s->read())
        s->inputMode();
    if ((primask & 1) == 0)
        interrupts();
    Cycles::next();
    return s;
}

// Look up the read. Memory gives the aligned pair, which serves a byte or
// a word read alike; a device gives only the byte the address selects, so
// a status read never consumes data, and a word read of a device is not
// served.
template <typename S>
void PinsH8500Engine<S>::serveRead(Signals *s) {
    if (!s->readMemory())
        return;
    const auto devs = this->devs<DevsMc6800>();
    const auto maddr = wrap(s->addr);
    if (devs->isSelected(maddr)) {
        s->data = Signals::lanes(devs->read(maddr));
    } else {
        s->data = Signals::readBus(mems<MemsH8500>(), maddr);
    }
}

template <typename S>
void PinsH8500Engine<S>::storeWrite(Signals *s) {
    if (!s->writeMemory())
        return;
    const auto devs = this->devs<DevsMc6800>();
    const auto mems = this->mems<MemsH8500>();
    const auto maddr = wrap(s->addr);
    if (s->wordWrite()) {
        if (devs->isSelected(maddr)) {
            devs->write(maddr, hi(s->data));
            devs->write(maddr + 1, lo(s->data));
        } else {
            mems->write_bus(maddr & ~1, s->data);
        }
    } else if (devs->isSelected(maddr)) {
        devs->write(maddr, s->lane());
    } else {
        mems->write_byte(maddr, s->lane());
    }
}

// Inject what |s| reads of |inst|: the bytes its bus moves, the even
// one highest.
template <typename S>
void PinsH8500Engine<S>::injectInst(Signals *s, const uint8_t *inst,
        uint_fast8_t len, uint32_t org) const {
    const auto a = Signals::busAddr(s->addr);
    uint16_t v = 0;
    for (auto b = 0u; b < Signals::BUS_BYTES; ++b)
        v = v << 8 | instByte(inst, len, org, a + b);
    s->inject(v);
}


template <typename S>
uint_fast8_t PinsH8500Engine<S>::execute(const uint8_t *inst, uint_fast8_t len,
        uint8_t *buf, uint32_t *addrs, uint_fast8_t max, uint32_t &org,
        uint32_t exit) {
    uint_fast8_t cap = 0;
    // |inst| is answered by address. |exit| is where the sequence ends --
    // a prefetch past the window looks just like falling through, so the
    // caller must say.
    const uint32_t leaves = exit == EXIT_ORG ? org : wrap(exit);
    bool started = false;
    // The exit may lie inside the window: it counts only once the last
    // byte has been fetched.
    bool fetchedAll = false;
    bool exited = false;
    auto s = resumeCycle(org);
    // Bound the damage: a wrong dump beats a hung debugger.
    auto guard = Cycles::MAX_CYCLES;
    while (guard--) {
        if (s->halt())
            break;
        const auto reading = s->read();
        // A read is in the window when any byte it moves is.
        const auto first = Signals::busAddr(s->addr);
        const auto last = first + Signals::BUS_BYTES - 1;
        const auto atExit = fetchedAll && reading && first <= leaves &&
                            leaves <= last;
        if (started && cap >= max && atExit) {
            exited = true;
            break;
        }
        if (reading)
            started = true;
        const auto end = org + len;
        const auto inWindow = reading && last >= org && first < end;
        if (inWindow && last >= end - 1)
            fetchedAll = true;
        // With no fetch status on the bus, a read just past the window is
        // taken for prefetch and gets NOPs; other reads outside it, an RTE
        // or a vector, come from memory.
        const auto prefetch = reading && first >= end &&
                              first < end + prefetch_bytes;
        if (inWindow || prefetch) {
            injectInst(s, inst, len, org);
        } else if (s->write()) {
            s->capture();
        }
        completeCycle(s);
        if (s->write()) {
            const auto put = [&](uint32_t a, uint8_t v) {
                if (cap < max) {
                    if (buf)
                        buf[cap] = v;
                    if (addrs)
                        addrs[cap] = wrap(a);
                    ++cap;
                }
            };
            if (s->wordWrite()) {
                put(s->addr & ~1, hi(s->data));
                put((s->addr & ~1) + 1, lo(s->data));
            } else {
                put(s->addr, s->lane());
            }
        }
        s = prepareCycle();
    }
    // The CPU is parked in |s|: the caller resumes from its address, which
    // is |leaves| unless the guard ran out.
    _cutShort = !exited;
    org = s->addr;
    return cap;
}

template <typename S>
void PinsH8500Engine<S>::execInst(
        const uint8_t *inst, uint_fast8_t len, uint32_t &org, uint32_t exit) {
    execute(inst, len, nullptr, nullptr, 0, org, exit);
}

template <typename S>
uint_fast8_t PinsH8500Engine<S>::captureWrites(const uint8_t *inst, uint_fast8_t len,
        uint8_t *buf, uint32_t *addrs, uint_fast8_t max, uint32_t &org,
        uint32_t exit) {
    return execute(inst, len, buf, addrs, max, org, exit);
}

// A vector is a word holding CP in its low byte, then PC.
template <typename S>
bool PinsH8500Engine<S>::answerVector(uint32_t vecAddr, uint32_t handler) {
    const uint8_t vector[] = {0, uint8_t(handler >> 16), uint8_t(handler >> 8),
            uint8_t(handler)};
    auto org = vecAddr;
    execute(vector, sizeof(vector), nullptr, nullptr, 0, org, handler);
    return !_cutShort;
}

// The read of the vector at |vec|, in page 0. A vector read and a program
// fetch look alike on the bus: findFrame() tells them apart.
template <typename S>
bool PinsH8500Engine<S>::isVector(const Signals *s, uint32_t vec) const {
    return s->read() && (s->addr & ~UINT32_C(1)) == vec;
}

// The frame an exception stacked shortly before its vector read |s|: SR
// lowest, then a word holding CP, then PC (Hardware Manual Table 4-3), as
// the writes left them in memory. Three word writes, or six byte writes
// on the H8/536. |from| becomes the first of them.
template <typename S>
bool PinsH8500Engine<S>::findFrame(const Signals *s, RegsH8500::Frame &frame,
        const Signals *&from) const {
    uint_fast8_t bytes = 0;
    uint32_t low = UINT32_MAX;
    for (auto i = 1; i <= frame_lookback && bytes < 6; ++i) {
        const auto t = s->prev(i);
        if (!t->write())
            continue;
        const auto word = t->wordWrite();
        bytes += word ? 2 : 1;
        const auto a = word ? t->addr & ~UINT32_C(1) : t->addr;
        if (a < low)
            low = a;
        from = t;
    }
    if (bytes < 6)
        return false;
    const auto mems = this->mems<MemsH8500>();
    frame.sr = mems->read16(low);
    frame.pc = static_cast<uint32_t>(mems->read(wrap(low + 3))) << 16 |
               mems->read16(wrap(low + 4));
    // TP:SP before the frame was stacked; the stack wraps within its page.
    frame.sp = (low & ~UINT32_C(0xFFFF)) | ((low + 6) & 0xFFFF);
    return true;
}

// Stop at an instruction boundary: NMI is taken there and the CPU parks in
// its vector read with the frame stacked. With |org| UINT32_MAX the CPU
// has no parked cycle, asleep, and NMI wakes it.
template <typename S>
bool PinsH8500Engine<S>::suspend(uint32_t org) {
    Signals *s;
    if (org == UINT32_MAX) {
        assert_nmi();
        s = prepareCycle();
    } else {
        s = resumeCycle(org);
        assert_nmi();
        completeCycle(s);
        s = prepareCycle();
    }
    // Bounded: with the stack in on-chip RAM the frame never shows.
    auto guard = nmi_ack_cycles;
    while (guard-- && !s->halt()) {
        if (isVector(s, InstH8500::VEC_NMI)) {
            RegsH8500::Frame frame;
            const Signals *from = nullptr;
            if (findFrame(s, frame, from)) {
                negate_nmi();
                // The frame and this read are the debugger's.
                Cycles::discard(from);
                regs<RegsH8500>()->parkInVector(s->addr, frame);
                return true;
            }
        }
        completeCycle(s);
        s = prepareCycle();
    }
    negate_nmi();
    cli.println(s->halt() ? "?halt: no NMI vector read (stack on chip?)"
                          : "?halt: no NMI vector read");
    return false;
}

// One instruction under trace: the restore sets T in the SR that RTE
// takes, and the trace exception after the instruction parks the CPU in
// its vector read; T is cleared as the trace is taken. An exception the
// instruction raises instead goes to its handler with T cleared, so NMI,
// asserted at its vector read, parks the CPU at the handler.
// ATTENTION: unverified whether a trace follows a trap as well.
template <typename S>
bool PinsH8500Engine<S>::step(bool show) {
    Cycles::reset();
    regs<RegsH8500>()->restore(true);
    if (_cutShort) {
        cli.println("?step: restore cut short");
        return false;
    }
    if (show)
        Cycles::reset();
    auto s = resumeCycle(regs<RegsH8500>()->parkedAt());
    auto parked = false;
    auto nmi = false;
    for (auto guard = Cycles::MAX_CYCLES; guard && !parked; --guard) {
        if (s->halt()) {
            // SLEEP: NMI wakes it.
            if (!suspend(UINT32_MAX))
                return false;
            parked = true;
            break;
        }
        RegsH8500::Frame frame;
        const Signals *from = nullptr;
        const auto vector = isException(s, frame, from);
        if (vector == InstH8500::VEC_TRACE || isHalt(s, frame, from)) {
            parked = maskBreak(s, frame);
            Cycles::discard(from);
            if (!parked)
                return false;
            break;
        }
        if (nmi && vector == InstH8500::VEC_NMI) {
            negate_nmi();
            Cycles::discard(from);
            regs<RegsH8500>()->parkInVector(s->addr, frame);
            parked = true;
            break;
        }
        if (vector != InstH8500::VEC_END && !nmi) {
            assert_nmi();
            nmi = true;
        }
        completeCycle(s);
        s = prepareCycle();
    }
    if (!parked) {
        negate_nmi();
        cli.println("?step: no trace vector read");
        return false;
    }
    Cycles::Hold hold;  // keep the step's cycles for printCycles()
    _regs->save();
    if (show)
        printCycles();
    return true;
}

// The vector |s| reads when it follows the frame an exception stacks;
// VEC_END otherwise. |frame| is that frame, and |from| its first write.
template <typename S>
uint32_t PinsH8500Engine<S>::isException(const Signals *s, RegsH8500::Frame &frame,
        const Signals *&from) const {
    if (!s->read() || s->addr >= InstH8500::VEC_END || (s->addr & 3) != 0 ||
            !findFrame(s, frame, from))
        return InstH8500::VEC_END;
    return s->addr;
}

// A read of the invalid instruction vector after a breakpoint reports a
// break. The stacked PC is the invalid instruction's own address
// (encoding sample, invalid-pc 0000).
template <typename S>
bool PinsH8500Engine<S>::isBreak(const Signals *s, RegsH8500::Frame &frame,
        const Signals *&from) const {
    return isVector(s, InstH8500::VEC_BREAK) && findFrame(s, frame, from) &&
           isBreakPoint(frame.pc);
}

// A read of the TRAPA #15 vector, pointing at itself, after a TRAPA #15
// reports the halt a program ends with.
template <typename S>
bool PinsH8500Engine<S>::isHalt(const Signals *s, RegsH8500::Frame &frame,
        const Signals *&from) const {
    if (!isVector(s, InstH8500::VEC_HALT) || !findFrame(s, frame, from))
        return false;
    const auto pc = wrap(frame.pc - InstH8500::HALT_PC_OFFSET);
    if (_mems->read(pc) != InstH8500::TRAPA ||
            _mems->read(pc + 1) != InstH8500::TRAPA_HALT)
        return false;
    const auto vec = InstH8500::VEC_HALT;
    const uint32_t handler = static_cast<uint32_t>(_mems->read(vec + 1)) << 16 |
                             mems<MemsH8500>()->read16(vec + 2);
    if (handler != vec)
        return false;
    frame.pc = pc;
    return true;
}

// A trace, a break or a halt leaves the interrupt mask as the program had
// it, so a pending interrupt could take the save's first fetch. NMI
// outranks them all: asserted as the vector is answered with the park
// origin, it is taken at the first boundary and masks everything. Its own
// frame is the debugger's; the program's state is |frame|.
// ATTENTION: that NMI is taken by that boundary is unverified.
template <typename S>
bool PinsH8500Engine<S>::maskBreak(Signals *s, const RegsH8500::Frame &frame) {
    static constexpr uint8_t VECTOR[] = {
            0,
            uint8_t(InstH8500::ORG_PARK >> 16),
            uint8_t(InstH8500::ORG_PARK >> 8),
            uint8_t(InstH8500::ORG_PARK),
    };
    const auto vecAddr = s->addr & ~UINT32_C(3);
    assert_nmi();
    auto guard = nmi_ack_cycles;
    while (guard-- && !s->halt()) {
        if (isVector(s, InstH8500::VEC_NMI)) {
            negate_nmi();
            regs<RegsH8500>()->parkInVector(s->addr, frame);
            return true;
        }
        const auto vector = s->read() && (s->addr & ~UINT32_C(3)) == vecAddr;
        const auto park = s->read() && s->addr >= InstH8500::ORG_PARK &&
                          s->addr < InstH8500::ORG_PARK + nmi_nop_bytes;
        if (vector || park) {
            // The vector, then NOPs at the park origin until NMI is taken.
            injectInst(s, VECTOR, sizeof(VECTOR), vecAddr);
        } else if (s->write()) {
            s->capture();
        }
        completeCycle(s);
        s = prepareCycle();
    }
    negate_nmi();
    cli.println("?break: no NMI vector read");
    return false;
}

// Free-run. Returns whether the CPU stopped at a boundary its registers
// can be saved from. The ring is left holding the program's cycles only.
template <typename S>
bool PinsH8500Engine<S>::loop() {
    auto s = resumeCycle(regs<RegsH8500>()->parkedAt());
    while (true) {
        const Signals *from;
        RegsH8500::Frame frame;
        if (isBreak(s, frame, from) || isHalt(s, frame, from)) {
            const auto parked = maskBreak(s, frame);
            Cycles::discard(from);
            return parked;
        }
        if (s->halt()) {
            // SLEEP: no bus cycle until an interrupt. The halt switch
            // only on a service tick: polled faster, console input
            // reached the ACIA seconds late.
            if (_devs->loop() && haltSwitch())
                return suspend(UINT32_MAX);
            s = prepareCycle(wait_poll_clocks);
            continue;
        }
        completeCycle(s);
        const auto serviced = _devs->loop();
        s = prepareCycle();
        // Only now, with a cycle recorded: suspend() opens with
        // resumeCycle(), which reads that slot back.
        if (serviced && haltSwitch())
            return s->halt() ? suspend(UINT32_MAX) : suspend(s->addr);
    }
}

template <typename S>
void PinsH8500Engine<S>::run() {
    _regs->restore();
    Cycles::reset();
    _startAt = _regs->nextIp();
    saveBreakInsts();
    startRunTimer();
    const auto stopped = loop();
    stopRunTimer();
    restoreBreakInsts();
    if (stopped) {
        Cycles::Hold hold;
        _regs->save();
    }
    disassembleCycles();
}

template <typename S>
void PinsH8500Engine<S>::printCycles() {
    const auto g = Signals::get();
    const auto cycles = g->diff(Signals::put());
    for (auto i = 0u; i < cycles; ++i) {
        g->next(i)->print();
        idle();
    }
}

// Without fetch status, a read is a fetch when it follows the last one;
// a fetch run starts where the instruction that broke the last one sends
// it: a branch's target, the word a return or a vector read last, or,
// past a register jump or with no anchor yet, three reads in sequence.
// Such a guessed run may begin inside an instruction: it is decoded from
// the first byte that explains where the CPU went next. Instructions
// prefetched past a taken branch never ran.
template <typename S>
uint_fast8_t PinsH8500Engine<S>::markFetches() {
    const auto g = Signals::get();
    const auto cycles = g->diff(Signals::put());
    const auto mems = this->mems<MemsH8500>();
    const uint32_t step = Signals::BUS_BYTES;
    const auto first = [](uint32_t addr) { return Signals::busAddr(addr); };
    // The reads from |i| on, at most three.
    const auto inSequence = [&](uint_fast8_t i) {
        auto a = first(g->next(i)->addr);
        auto n = 0u;
        for (auto j = i + 1; j < cycles && n < 2; ++j) {
            const auto t = g->next(j);
            if (!t->read())
                continue;
            if (first(t->addr) != a + step)
                return false;
            a += step;
            ++n;
        }
        return n == 2;
    };
    // Whether the read at |i| goes on from one of the few reads before it,
    // as a prefetch resuming after a data read does: no run starts there.
    const auto continues = [&](uint_fast8_t i) {
        const auto a = first(g->next(i)->addr);
        auto n = 0u;
        for (auto j = i; j-- > 0 && n < 4;) {
            const auto t = g->next(j);
            if (!t->read())
                continue;
            if (first(t->addr) + step == a)
                return true;
            ++n;
        }
        return false;
    };
    const auto runStarts = [&](uint_fast8_t i) {
        return !continues(i) && inSequence(i);
    };
    for (auto i = 0u; i < cycles; ++i)
        g->next(i)->clearFetch();

    // Instructions decoded since the run began.
    struct Decoded {
        uint32_t addr;
        uint32_t target;
        uint8_t cycle;
        uint8_t len;
        Flow flow;
    } decoded[Cycles::MAX_CYCLES];
    uint_fast8_t count = 0;
    // The cycle that fetched each of the last bytes.
    uint8_t byteCycle[256];
    bool anchored = false;
    // The run began where no instruction is known to start.
    bool guessed = false;
    uint32_t runStart = 0, next = 0, fetched = 0;
    uint16_t lastWord = 0;
    uint_fast8_t popBytes = 0;  // data bytes read since a FLOW_POP
    bool vectorRead = false;    // the last data read was of a vector
    uint_fast8_t ran = 0;

    const auto confirm = [&](uint_fast8_t upTo) {
        for (auto k = 0u; k < upTo; ++k) {
            g->next(decoded[k].cycle)->markFetch(true);
            if (ran < sizeof(_ran) / sizeof(_ran[0]))
                _ran[ran++] = Ran{decoded[k].addr, decoded[k].cycle};
        }
        count = 0;
    };
    const auto begin = [&](uint_fast8_t i, uint32_t to, bool guess) {
        anchored = true;
        guessed = guess;
        runStart = next = to;
        fetched = first(g->next(i)->addr);
        popBytes = 0;
    };
    // Decodes what has been fetched whole. A probe from a guessed start
    // only stops at what is no instruction.
    const auto decode = [&](bool probe) {
        while (next < fetched && count < Cycles::MAX_CYCLES) {
            const auto len = mems->insnLength(next);
            if (len == 0 || len > max_insn) {
                if (probe)
                    return;
                // Not an instruction: an invalid one traps, unless the
                // run was anchored on data, which is given up.
                if (next == runStart) {
                    anchored = false;
                    count = 0;
                } else {
                    decoded[count++] =
                            Decoded{next, 0, byteCycle[next & 0xFF], 1, FLOW_POP};
                    popBytes = 0;
                    next = fetched;
                }
                return;
            }
            if (next + len > fetched)
                return;
            uint8_t code[max_insn];
            for (auto b = 0u; b < len; ++b)
                code[b] = mems->get_code(next + b);
            uint32_t target = 0;
            const auto flow = flowOf(code, next, len, target);
            decoded[count++] = Decoded{
                    next, target, byteCycle[next & 0xFF], uint8_t(len), flow};
            if (!probe && (flow == FLOW_POP || flow == FLOW_LDM))
                popBytes = 0;
            next += len;
        }
    };
    const auto redecode = [&](uint32_t from) {
        count = 0;
        next = from;
        decode(true);
    };
    // A taken branch, a return or a trap: the first that explains the read
    // at |s| caused it.
    const auto causeOf = [&](const Signals *s) {
        const auto a = first(s->addr);
        for (auto k = 0u; k < count; ++k) {
            const auto &d = decoded[k];
            // Only the prefetch lies past the instruction that redirects
            // the CPU; one further back went on.
            if (d.addr + d.len + prefetch_bytes + step < fetched)
                continue;
            if ((d.flow == FLOW_BRANCH && a == first(d.target)) ||
                    (d.flow == FLOW_POP && popBytes >= 2 &&
                            (s->addr & 0xFFFF) == lastWord))
                return int_fast16_t(k);
        }
        return int_fast16_t(-1);
    };
    // A guessed run decoded from the first byte that makes |fits| true;
    // as guessed if none does.
    const auto realign = [&](auto fits) {
        if (!guessed || fits())
            return;
        for (auto off = 1u; off < max_insn && runStart + off < fetched; ++off) {
            redecode(runStart + off);
            if (fits()) {
                guessed = false;
                return;
            }
        }
        const auto bytes = popBytes;
        count = 0;
        next = runStart;
        decode(false);
        popBytes = bytes;
    };
    for (auto i = 0u; i < cycles; ++i) {
        const auto s = g->next(i);
        if (!s->read())
            continue;
        const auto a = first(s->addr);
        auto fetch = false;
        if (!anchored) {
            if (_startAt != UINT32_MAX && a == first(_startAt)) {
                count = 0;
                begin(i, _startAt, false);
                fetch = true;
            } else if (runStarts(i)) {
                count = 0;
                begin(i, s->addr, true);
                fetch = true;
            }
        } else if (a == fetched) {
            fetch = true;
        } else {
            realign([&] { return causeOf(s) >= 0; });
            const auto cause = causeOf(s);
            // An exception between instructions reads its vector.
            const auto vector = vectorRead && (s->addr & 0xFFFF) == lastWord;
            auto waiting = false;
            for (auto k = 0u; k < count; ++k) {
                const auto f = decoded[k].flow;
                if ((f == FLOW_POP || f == FLOW_LDM) && popBytes < 16)
                    waiting = true;
            }
            if (cause >= 0) {
                confirm(cause + 1);
                begin(i,
                        decoded[cause].flow == FLOW_BRANCH
                                ? decoded[cause].target
                                : (s->addr & ~UINT32_C(0xFFFF)) | lastWord,
                        false);
                fetch = true;
            } else if ((vector || !waiting) && runStarts(i)) {
                // Instructions decoded so far ran, up to a register jump.
                auto upTo = count;
                for (auto k = 0u; k < count; ++k) {
                    if (decoded[k].flow == FLOW_INDIRECT) {
                        upTo = k + 1;
                        break;
                    }
                }
                confirm(upTo);
                begin(i, s->addr, true);
                fetch = true;
            }
        }
        if (!fetch) {
            lastWord = step == 2 ? s->data
                                 : uint16_t(lastWord << 8 | (s->data & 0xFF));
            popBytes += step;
            vectorRead = s->addr < InstH8500::VEC_END;
            continue;
        }
        s->markFetch(false);
        for (auto b = 0u; b < step; ++b)
            byteCycle[(fetched + b) & 0xFF] = i;
        fetched += step;
        decode(false);
    }
    // The last run ran up to where the CPU stopped, an instruction's start.
    const auto stop = _regs->nextIp();
    auto upTo = count;
    if (anchored && runStart <= stop && stop <= fetched) {
        realign([&] {
            if (next == stop)
                return true;
            for (auto k = 0u; k < count; ++k) {
                if (decoded[k].addr == stop)
                    return true;
            }
            return false;
        });
        upTo = 0;
        while (upTo < count && decoded[upTo].addr < stop)
            ++upTo;
    }
    confirm(upTo);
    return ran;
}

// From the instruction that leaves |_lineLimit| to print.
template <typename S>
const SignalsImpl *PinsH8500Engine<S>::findBacktraceStart() {
    const auto g = Signals::get();
    const auto ran = markFetches();
    if (ran > _lineLimit) {
        const auto &r = _ran[ran - _lineLimit];
        _startAt = r.addr;
        return g->next(r.cycle);
    }
    if (ran)
        _startAt = _ran[0].addr;
    return ran ? g->next(_ran[0].cycle) : g;
}

// One line per instruction that ran, and every data access; fetches only
// when verbose. Cycles before the first fetch run print as they are.
template <typename S>
void PinsH8500Engine<S>::printBacktrace() {
    const auto ran = markFetches();
    _startAt = UINT32_MAX;
    const auto g = Signals::get();
    const auto cycles = g->diff(Signals::put());
    auto k = 0u;
    for (auto i = 0u; i < cycles; ++i) {
        const auto s = g->next(i);
        for (; k < ran && _ran[k].cycle == i; ++k)
            _mems->disassemble(_ran[k].addr, 1);
        if (!s->fetch() || Debugger.verbose())
            s->print();
        idle();
    }
}

}  // namespace h8500
}  // namespace debugger
#endif /* __PINS_H8500_ENGINE_H__ */

// Local Variables:
// mode: c++
// c-basic-offset: 4
// tab-width: 4
// End:
// vim: set ft=cpp et ts=4 sw=4:
