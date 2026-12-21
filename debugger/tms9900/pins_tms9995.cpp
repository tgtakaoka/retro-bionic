#include "pins_tms9995.h"
#include "debugger.h"
#include "devs_tms9900.h"
#include "digital_bus.h"
#include "mems_tms9995.h"
#include "regs_tms9995.h"
#include "seq_tms9900.h"
#include "signals_tms9995.h"

namespace debugger {
namespace tms9995 {

using tms9900::SeqTms9900;

// clang-format off
/**
 * TMS9995 memory cycle (Data Manual Figure 28), four CLKIN periods per
 * CLKOUT period. Each CLKOUT edge follows a CLKIN fall by td1, 5-150 ns.
 *         __    __    __    __    __
 *  CLKIN |  |__|  |__|  |__|  |__|  |__
 *        #0    #1    #2    #3    #4
 *         \___________ ___________
 * CLKOUT              /           \_____
 *        ____________________________
 *   ADDR X___________________________X__  valid td2 after CLKOUT fall
 *        __
 * #MEMEN   \_________________________/    low td3 after CLKOUT fall
 *        _____________             ___
 *  #DBIN              \___________/       low td5 after CLKOUT rise
 *    #WE              \___________/       low td10 after CLKOUT rise
 *    IAQ   ___________/           \___    high td7 after CLKOUT rise
 *   DATA  ------------<  read in >----    latched at CLKOUT fall
 *  READY                         ^        sampled at CLKOUT fall
 *
 * prepareCycle() clocks from CLKIN #0 to #3. CLKOUT rises td1 after #2,
 * so by #3 the control outputs have settled or nearly so: it waits for
 * the rise and reads the address and control. completeCycle() serves the
 * cycle and drops CLKIN #4, whose CLKOUT fall latches a read's data and
 * READY. A cycle the debugger holds is parked between the two, with
 * CLKIN low and READY low; idle() keeps the CPU clocked by adding wait
 * states to it. Nothing waits for a CLKOUT fall: the data bus turns back
 * to input at #2, long after it.
 */
// clang-format on

namespace {

// fext: 8-12 MHz; tWH1, tWL1: half of tc1 (Data Manual 5.4, 5.5). The
// bit-banged clock runs slower than fext's minimum, as it always has.
// Measured on the bench chip: CLKIN low 64 ns, high 48 ns at least, and
// td1 72-80 ns.
constexpr auto clkin_lo_ns = 40;
constexpr auto clkin_hi_ns = 30;
// td5, td7, td9, td10: #DBIN, IAQ, write data and #WE at most 40 ns after
// a CLKOUT rise; CLKOUT is read high at #3 well after it rose.
constexpr auto control_settle_ns = 40;
// #0's low phase, the rest of it spent finishing the cycle before.
constexpr auto clkin0_lo_ns = 20;
// td1: a CLKOUT edge at most 150 ns after its CLKIN fall.
constexpr auto clkout_wait_ns = 400;
// tsu2: read data at least 65 ns before the CLKOUT fall, td1 after #4.
constexpr auto data_setup_ns = 60;
// tsu1: READY at least 100 ns before the CLKOUT fall that samples it.
constexpr auto ready_setup_ns = 100;

const uint8_t PINS_LOW[] = {
        PIN_CLKIN,
        PIN_RESET,
        PIN_READY,
        PIN_CRUIN,
};

const uint8_t PINS_HIGH[] = {
        PIN_NMI,
        PIN_INT1,
        PIN_INT4,
        PIN_HOLD,
};

const uint8_t PINS_INPUT[] = {
        PIN_CLKOUT,
        PIN_MEMEN,
        PIN_DBIN,
        PIN_WE,
        PIN_IAQ,
        PIN_D7,
        PIN_D6,
        PIN_D5,
        PIN_D4,
        PIN_D3,
        PIN_D2,
        PIN_D1,
        PIN_D0,
        PIN_AL15,
        PIN_AL14,
        PIN_AL13,
        PIN_AL12,
        PIN_AL11,
        PIN_AL10,
        PIN_AL9,
        PIN_AL8,
        PIN_AM7,
        PIN_AM6,
        PIN_AM5,
        PIN_AM4,
        PIN_AH3,
        PIN_AH2,
        PIN_AH1,
        PIN_AH0,
};

inline void clkin_lo() {
    digitalWriteFast(PIN_CLKIN, LOW);
}

inline void clkin_hi() {
    digitalWriteFast(PIN_CLKIN, HIGH);
}

// One whole CLKIN period, starting low.
inline void clkin_cycle() {
    clkin_lo();
    delayNanoseconds(clkin_lo_ns);
    clkin_hi();
    delayNanoseconds(clkin_hi_ns);
}

inline bool clkout_high() {
    return digitalReadFast(PIN_CLKOUT) != LOW;
}

uint32_t clkout_wait_cycles;

// Waits for CLKOUT to read |high|, at most clkout_wait_ns.
bool wait_clkout(bool high) {
    const uint32_t start = ARM_DWT_CYCCNT;
    while (clkout_high() != high) {
        if (ARM_DWT_CYCCNT - start >= clkout_wait_cycles)
            return false;
    }
    return true;
}

inline void assert_reset() {
    digitalWriteFast(PIN_RESET, LOW);
}

inline void negate_reset() {
    digitalWriteFast(PIN_RESET, HIGH);
}

inline void assert_ready() {
    digitalWriteFast(PIN_READY, HIGH);
}

inline void negate_ready() {
    digitalWriteFast(PIN_READY, LOW);
}

// From CLKIN #0 (low) to #2's high phase. The data bus turns back to
// input before #2: past the CLKOUT fall that latched a read (th2 0 ns),
// before the CLKOUT rise a write drives data after.
inline void clock_to_clkin2_hi() {
    delayNanoseconds(clkin0_lo_ns);
    clkin_hi();
    delayNanoseconds(clkin_hi_ns);
    clkin_lo();
    delayNanoseconds(clkin_lo_ns);
    clkin_hi();
    delayNanoseconds(clkin_hi_ns);
    SignalsTms9995::inputMode();
    clkin_lo();
    delayNanoseconds(clkin_lo_ns);
    clkin_hi();
}

// #3, then the CLKOUT rise #2 made, and the control outputs settled.
inline void clock_to_clkin3_control() {
    clkin_lo();
    wait_clkout(true);
    delayNanoseconds(control_settle_ns);
}

// From CLKIN #0 (low) to #3, past the CLKOUT rise.
inline void clock_to_clkin3() {
    clock_to_clkin2_hi();
    delayNanoseconds(clkin_hi_ns);
    clock_to_clkin3_control();
}

// From CLKIN #3 (low) to #4, which drops CLKOUT td1 later, holding the
// high phase for |hi_ns|.
inline void clock_to_clkin4(uint32_t hi_ns) {
    clkin_hi();
    delayNanoseconds(hi_ns);
    clkin_lo();
}

}  // namespace

PinsTms9995::PinsTms9995() {
    const auto devs = new tms9900::DevsTms9900();
    _devs = devs;
    _mems = new MemsTms9995(this, devs);
    _regs = new RegsTms9995(this, _mems);
}

void PinsTms9995::resetPins() {
    clkout_wait_cycles = clkout_wait_ns * (F_CPU_ACTUAL / 1000000) / 1000;
    pinsMode(PINS_LOW, sizeof(PINS_LOW), OUTPUT, LOW);
    pinsMode(PINS_HIGH, sizeof(PINS_HIGH), OUTPUT, HIGH);
    pinsMode(PINS_INPUT, sizeof(PINS_INPUT), INPUT);

    // Clock the CPU in reset, then find the CLKIN fall that drops CLKOUT.
    assert_reset();
    for (auto i = 0; i < 64; ++i)
        clkin_cycle();
    for (auto i = 0; i < 16; ++i) {
        clkin_hi();
        delayNanoseconds(clkin_hi_ns);
        const auto high = clkout_high();
        clkin_lo();
        if (high && wait_clkout(false))
            break;
        delayNanoseconds(clkin_lo_ns);
        if (i == 15)
            cli.println("?TMS9995: no CLKOUT");
    }
    // RESET rises with READY low, so no automatic first wait state; the
    // CLKOUT fall a CLKOUT period on latches it, then READY may rise.
    negate_reset();
    clock_to_clkin3();
    clock_to_clkin4(clkin_hi_ns);

    Cycles::reset();
    pauseCycle();
    _regs->save();
    _regs->reset();
}

// The address is valid by #2, so #2's high phase reads it, checks for a
// device there and stages the memory byte on the data port, still an
// input, in case the cycle reads it.
Signals *PinsTms9995::prepareCycle() {
    clock_to_clkin2_hi();
    auto s = SignalsTms9995::put();
    s->getAddress();
    _device = _devs->isSelected(s->addr);
    s->data = *DmaMemory::byteAt(s->addr);
    busWrite(DATA, s->data);
    clock_to_clkin3_control();
    s->getControl();
    return s;
}

Signals *PinsTms9995::completeCycle(Signals *_s) {
    auto s = static_cast<SignalsTms9995 *>(_s);
    if (s->read()) {
        if (!s->readMemory()) {
            s->outData();
        } else if (is_internal(s->addr)) {
            s->data = 0;  // never on the bus
        } else if (_device) {
            s->data = _devs->read(s->addr);
            s->outData();
        } else {
            busMode(DATA, OUTPUT);  // the byte staged
        }
        clock_to_clkin4(data_setup_ns);
        Cycles::next();
    } else if (s->write()) {
        s->getData();
        if (s->writeMemory() && !is_internal(s->addr))
            mems<MemsTms9995>()->write(s->addr, s->data);
        clock_to_clkin4(clkin_hi_ns);
        Cycles::next();
    } else {
        clock_to_clkin4(clkin_hi_ns);
    }
    return s;
}

// The parked cycle's signals hold while CLKIN is stopped.
Signals *PinsTms9995::resumeCycle(uint16_t) {
    auto s = SignalsTms9995::put();
    s->getAddress();
    s->getControl();
    assert_ready();
    delayNanoseconds(ready_setup_ns);
    return s;
}

// READY drops after the CLKOUT fall that ends the cycle (th1 0 ns), not
// within its 100 ns setup.
Signals *PinsTms9995::pauseCycle() {
    wait_clkout(false);
    negate_ready();
    return prepareCycle();
}

// READY low adds a wait state to a parked external memory cycle; the CPU
// stays in it. Other cycles take no wait states, so they stay stopped.
void PinsTms9995::idle() {
    auto s = SignalsTms9995::put();
    if (s->memory() && !is_internal(s->addr)) {
        clock_to_clkin4(clkin_hi_ns);
        clock_to_clkin3();
    }
}

void PinsTms9995::cycle() {
    completeCycle(resumeCycle());
    pauseCycle();
}

void PinsTms9995::inject(uint8_t data) {
    completeCycle(resumeCycle()->inject(data));
    pauseCycle();
}

uint8_t PinsTms9995::capture() {
    auto s = completeCycle(resumeCycle()->capture());
    pauseCycle();
    return s->data;
}

// The debugger reaches on-chip memory only through the CPU: each access
// below injects a move between it and an address the CPU shows on the
// bus. JMP $-6 brings the PC back to where it was parked.
namespace {
constexpr uint16_t JMP_6 = 0x10FC;  // JMP $-6
constexpr uint16_t ZERO = 0x0000;   // @>0000
}  // namespace

uint8_t PinsTms9995::internal_read(uint16_t addr) {
    // MOVB @addr, @>0000; I:I:s:s:R:d:d:i:i:W
    const auto MOVB = SeqTms9900().movbFrom(addr);
    injectReads(MOVB.data(), MOVB.size());  // I:I:s:s; MOVB @addr,
    cycle();                                // R      ; on-chip read
    injectReads(&ZERO, 1);                  // d:d    ; @>0000
    injectReads(&JMP_6, 1);                 // i:i    ; JMP $-6
    const auto data = capture();            // W ; the byte read
    cycle();                                // the JMP finishes
    return data;
}

void PinsTms9995::internal_write(uint16_t addr, uint8_t data) {
    // MOVB @>0000, @addr; I:I:s:s:R:d:d:i:i:W
    static constexpr auto MOVB = SeqTms9900().movbFrom(0x0000);
    injectReads(MOVB.data(), MOVB.size());  // I:I:s:s; MOVB @>0000,
    inject(data);                           // R      ; the byte to write
    injectReads(&addr, 1);                  // d:d    ; @addr
    injectReads(&JMP_6, 1);                 // i:i    ; JMP $-6
    cycle();                                // W      ; on-chip write
    cycle();                                // the JMP finishes
}

uint16_t PinsTms9995::internal_read16(uint16_t addr) {
    // MOV @addr, @>0000; I:I:s:s:R:d:d:i:i:W:w
    uint16_t data;
    const auto MOV = SeqTms9900().movFrom(addr);
    injectReads(MOV.data(), MOV.size());  // I:I:s:s; MOV @addr,
    cycle();                              // R      ; on-chip read
    injectReads(&ZERO, 1);                // d:d    ; @>0000
    injectReads(&JMP_6, 1);               // i:i    ; JMP $-6
    captureWrites(&data, 1);              // W:w    ; the word read
    cycle();                              // the JMP finishes
    return data;
}

void PinsTms9995::internal_write16(uint16_t addr, uint16_t data) {
    // MOV @>0000, @addr; I:I:s:s:R:r:d:d:i:i:W
    const auto MOV = SeqTms9900().movFrom(0x0000).srcData(data).dst(addr);
    injectReads(MOV.data(), MOV.size());  // I:I:s:s:R:r:d:d; MOV @>0000, @addr
    injectReads(&JMP_6, 1);               // i:i            ; JMP $-6
    cycle();                              // W              ; on-chip write
    cycle();                              // the JMP finishes
}

// Answers the CPU's reads with |data|, words high byte first; an on-chip
// read takes a whole word in one cycle and ignores the bus.
void PinsTms9995::injectReads(const uint16_t *data, uint_fast8_t len) {
    auto s = resumeCycle();
    auto high = true;
    for (uint_fast8_t i = 0; i < len;) {
        const auto word = data[i];
        s->inject(high ? hi(word) : lo(word));
        completeCycle(s);
        if (s->read()) {
            if (is_internal(s->addr)) {
                i++;
            } else {
                high = !high;
                if (high)
                    i++;
            }
        }
        s = (i < len) ? prepareCycle() : pauseCycle();
    }
}

// Captures the CPU's writes as words, high byte first; an on-chip write
// shows no data on the bus, so it is read back from the chip.
void PinsTms9995::captureWrites(uint16_t *buf, uint_fast8_t len) {
    uint16_t addr[8];
    auto s = resumeCycle();
    auto high = true;
    for (uint_fast8_t i = 0; i < len;) {
        completeCycle(s->capture());
        if (s->write()) {
            addr[i] = s->addr;
            if (is_internal(s->addr)) {
                i++;
            } else {
                if (high) {
                    buf[i] = uint16(s->data, 0);
                } else {
                    buf[i] |= s->data;
                }
                high = !high;
                if (high)
                    i++;
            }
        }
        s = (i < len) ? prepareCycle() : pauseCycle();
    }
    for (uint_fast8_t i = 0; i < len; ++i) {
        if (is_internal(addr[i]))
            buf[i] = internal_read16(addr[i]);
    }
}

void PinsTms9995::assertInt(uint8_t name_) {
    const auto name = static_cast<tms9900::IntrName>(name_);
    if (name == tms9900::INTR_NMI)
        digitalWriteFast(PIN_NMI, LOW);
    if (name == tms9900::INTR_INT1)
        digitalWriteFast(PIN_INT1, LOW);
    if (name == tms9900::INTR_INT4)
        digitalWriteFast(PIN_INT4, LOW);
}

void PinsTms9995::negateInt(uint8_t name_) {
    const auto name = static_cast<tms9900::IntrName>(name_);
    if (name == tms9900::INTR_NMI)
        digitalWriteFast(PIN_NMI, HIGH);
    if (name == tms9900::INTR_INT1)
        digitalWriteFast(PIN_INT1, HIGH);
    if (name == tms9900::INTR_INT4)
        digitalWriteFast(PIN_INT4, HIGH);
}

}  // namespace tms9995
}  // namespace debugger

// Local Variables:
// mode: c++
// c-basic-offset: 4
// tab-width: 4
// End:
// vim: set ft=cpp et ts=4 sw=4:
