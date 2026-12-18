#ifndef __SIGNALS_H8500_H__
#define __SIGNALS_H8500_H__

#include "digital_bus.h"
#include "pins_h8500.h"
#include "signals.h"

namespace debugger {
namespace h8500 {

template <typename>
struct PinsH8500Engine;

// What either chip's bus cycle records: the strobes and the marks. Each
// chip's Signals adds its address and data buses.
struct SignalsH8500 : SignalsImpl {
    // Whether #AS is asserted, with the strobes and the clock as it opens
    // the cycle. Polled.
    bool getControl() {
        cntl() = busRead(CNTL);
        return (cntl() & AS) == 0;
    }
    // The strobes once they settle: #RD, or the write strobes that pick
    // the byte lanes.
    bool getStrobes() {
        strobes() = busRead(CNTL);
        return (strobes() & (RD | HWR | LWR)) != (RD | HWR | LWR);
    }

    bool read() const { return (strobes() & RD) == 0; }
    bool write() const { return (strobes() & (HWR | LWR)) != (HWR | LWR); }

    // No bus cycle for a long time: SLEEP, or a program running from
    // on-chip memory.
    void markHalt() { cntl() = strobes() = NONE, mark() = HALT; }
    bool halt() const { return mark() == HALT; }
    void clearMark() { mark() = 0; }
    // Set by the backtrace: a read that fetched instruction bytes, and the
    // fetch of the first byte of an instruction that ran.
    void markFetch(bool start) { mark() |= start ? FETCH | START : FETCH; }
    void clearFetch() { mark() &= ~(FETCH | START); }
    bool fetch() const { return mark() & FETCH; }
    bool start() const { return mark() & START; }

    // cntl() bits: P9.04-P9.08 as CNTL reads them.
    enum : uint8_t {
        AS = 0x01,
        RD = 0x02,
        HWR = 0x04,
        LWR = 0x08,
        PHI = 0x10,
        NONE = 0x1F,
    };

protected:
    template <typename>
    friend struct PinsH8500Engine;
    enum : uint8_t { HALT = 1, FETCH = 2, START = 4 };
    // As #AS opens the cycle.
    uint8_t cntl() const { return _signals[0]; }
    uint8_t &cntl() { return _signals[0]; }
    // Once a data strobe asserts.
    uint8_t strobes() const { return _signals[1]; }
    uint8_t &strobes() { return _signals[1]; }
    uint8_t mark() const { return _signals[3]; }
    uint8_t &mark() { return _signals[3]; }

    // The four address bits P30-P33, then P34-P37 above them, of one read.
    static uint32_t nibbles() {
        const auto v = busValue(ADDR, PIN(ADDR));
        return (v & 0xF) | (v >> 12 & 0xF0);
    }
};

// 74HCS153 and 74AHCT157 select to output: 15ns at most at 5V.
constexpr auto asel_delay_ns = 15;

}  // namespace h8500
}  // namespace debugger
#endif /* __SIGNALS_H8500_H__ */

// Local Variables:
// mode: c++
// c-basic-offset: 4
// tab-width: 4
// End:
// vim: set ft=cpp et ts=4 sw=4:
