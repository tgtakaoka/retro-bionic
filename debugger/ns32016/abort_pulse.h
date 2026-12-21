#ifndef __ABORT_PULSE_H__
#define __ABORT_PULSE_H__

#include <Arduino.h>

#include "pins_ns32016.h"
#include "pwm_clock.h"

namespace debugger {
namespace ns32016 {

/**
 * One-clock #ABT pulses on #RST/#ABT from FlexPWM3_1_B, which counts the
 * same bus clock as CLK. The submodule runs over |clocks| CPU clocks with
 * one pulse in them, and its output is let through for one such period.
 * The output is inverted, so masked is high.
 */
struct AbortPulse {
    static constexpr uint32_t clocks = 64;
    // The pulse starts this many CPU clocks into the period, or one more.
    static constexpr uint32_t lead_in = 4;
    static constexpr uint32_t cycles_per_count = 4;

    using Pwm = PwmClock<PIN_RST>;
    using Clk = PwmClock<PIN_CLK>;
    static constexpr uint16_t bm = 1 << Pwm::Pin::submodule;

    /** Forget the pin: reset has made it a GPIO. */
    void release() {
        _ready = false;
    }

    /** Hand #RST/#ABT, high, to the PWM, whose output is high by then. */
    void begin() {
        if (_ready)
            return;
        auto &p = Pwm::pwm();
        auto &s = Pwm::sm();
        _clk = Clk::period();
        p.MCTRL |= FLEXPWM_MCTRL_CLDOK(bm);
        s.CTRL = FLEXPWM_SMCTRL_FULL;
        s.CTRL2 = (s.CTRL2 & ~FLEXPWM_SMCTRL2_FORCE_SEL(7)) |
                  FLEXPWM_SMCTRL2_FORCE_SEL(2);
        s.INIT = 0;
        s.VAL1 = clocks * _clk - 1;
        s.VAL4 = lead_in * _clk;
        s.VAL5 = (lead_in + 1) * _clk;
        p.MCTRL |= FLEXPWM_MCTRL_LDOK(bm);
        Pwm::mask(true);
        s.OCTRL |= FLEXPWM_SMOCTRL_POLB;
        p.OUTEN |= FLEXPWM_OUTEN_PWMB_EN(bm);
        // Past the reload of the longest period there may have been.
        delayMicroseconds(1000);
        place(measure());
        // The period with the pulse in its place loads, still masked.
        delayMicroseconds(100);
        Pwm::Pin::pad() = Pwm::Pin::mux;
        _ready = true;
    }

    /**
     * Let one pulse out and return as it begins; close() must follow within
     * the period. Called with interrupts masked.
     */
    void open() {
        const uint32_t period = clocks * _clk;
        // The mask takes effect at the next reload: the wait below tells the
        // next period by its low count.
        waitBetween(period * 3 / 8, period / 2);
        _closed = Pwm::pwm().MASK;
        Pwm::mask(false);
        while (Pwm::count() > period / 4)
            ;
        waitBetween(_on, period);
    }

    /** Close the output behind the pulse, over by now. */
    void close() { Pwm::pwm().MASK = _closed; }

private:
    bool _ready = false;
    uint16_t _clk = 15;
    uint16_t _closed = 0;
    uint16_t _on = 0;

    // The pulse from |offset| counts after one of its clocks' start.
    void place(uint16_t offset) {
        auto &s = Pwm::sm();
        _on = lead_in * _clk + offset;
        Pwm::pwm().MCTRL |= FLEXPWM_MCTRL_CLDOK(bm);
        s.VAL4 = _on;
        s.VAL5 = _on + _clk;
        Pwm::pwm().MCTRL |= FLEXPWM_MCTRL_LDOK(bm);
    }

    static void waitBetween(uint32_t from, uint32_t to) {
        uint32_t n;
        do {
            n = Pwm::count();
        } while (n < from || n >= to);
    }

    // This counter's count, modulo the clock's, as the clock's is 0: the two
    // read one after the other, the quickest pair of some.
    uint16_t measure() const {
        uint16_t offset = 0;
        uint32_t best = UINT32_MAX;
        noInterrupts();
        for (auto i = 0; i < 32; ++i) {
            const uint32_t t0 = ARM_DWT_CYCCNT;
            const uint32_t a = Pwm::count();
            const uint32_t b = Clk::count();
            const uint32_t t2 = ARM_DWT_CYCCNT;
            if (t2 - t0 < best) {
                best = t2 - t0;
                const uint32_t apart =
                        ((t2 - t0) / 2 + cycles_per_count / 2) / cycles_per_count;
                offset = (a + apart + 64 * _clk - b) % _clk;
            }
        }
        interrupts();
        return offset;
    }
};

}  // namespace ns32016
}  // namespace debugger
#endif /* __ABORT_PULSE_H__ */

// Local Variables:
// mode: c++
// c-basic-offset: 4
// tab-width: 4
// End:
// vim: set ft=cpp et ts=4 sw=4:
