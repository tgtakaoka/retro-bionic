#include "tick.h"
#include "debugger.h"

namespace debugger {

namespace {
constexpr uint8_t STATUS = 0;
constexpr uint8_t INTR = 1;
constexpr uint8_t RATE = 2;
constexpr uint8_t MISSED = 3;

constexpr uint8_t PENDING = 0x80;
constexpr uint8_t RUN = 0x01;

constexpr uint32_t PERIOD_MAX = 1000000;  // us, at 1 Hz
}  // namespace

void Tick::print() const {
    const auto radix = Debugger.target().inputRadix();
    cli.print("  #IRQ: ");
    cli.printNum(_intr, radix, Debugger::numDigits(8, radix));
    cli.print(" rate: ");
    cli.printDec(_rate);
    cli.println(_run ? " Hz, running" : " Hz, stopped");
}

void Tick::reset() {
    acknowledge();
    _intr = 0;
    _rate = RATE_DEFAULT;
    _run = false;
    _missed = 0;
}

// Ticks keep their period from one to the next; those of a longer pause,
// such as a halt, come as one, and MISSED counts the others.
bool Tick::loop() {
    if (!_enabled)
        return false;
    if (_run) {
        const auto now = micros();
        // Never further ahead than the longest period: a halt may last longer
        // than half of what micros() counts.
        if (_due - now - 1 >= PERIOD_MAX) {
            const uint32_t late = (now - _due) / period();
            _due += (late + 1) * period();
            _missed += _pending ? late + 1 : late;
            if (!_pending) {
                _pending = true;
                if (_intr)
                    Debugger.target().assertInt(_intr);
            }
        }
    }
    return true;
}

void Tick::acknowledge() {
    if (_pending) {
        _pending = false;
        if (_intr)
            Debugger.target().negateInt(_intr);
    }
}

uint16_t Tick::peek(uint32_t addr) const {
    switch (addr - _base_addr) {
    case STATUS:
        return (_pending ? PENDING : 0) | (_run ? RUN : 0);
    case INTR:
        return _intr;
    case RATE:
        return _rate;
    case MISSED:
        return _missed < 255 ? _missed : 255;
    default:
        return 0;
    }
}

uint16_t Tick::read(uint32_t addr) {
    const auto data = peek(addr);
    if (addr - _base_addr == STATUS)
        acknowledge();
    if (addr - _base_addr == MISSED)
        _missed -= data;
    return data;
}

void Tick::write(uint32_t addr, uint16_t data) {
    switch (addr - _base_addr) {
    case STATUS: {
        const auto run = (data & RUN) != 0;
        if (run && !_run)
            _due = micros() + period();
        _run = run;
        acknowledge();
        break;
    }
    case INTR: {
        // A tick waiting on the old name moves to the new one.
        const auto pending = _pending;
        acknowledge();
        _intr = data;
        if (pending) {
            _pending = true;
            if (_intr)
                Debugger.target().assertInt(_intr);
        }
        break;
    }
    case RATE:
        if (data & 0xFF)
            _rate = data;
        break;
    }
}

}  // namespace debugger

// Local Variables:
// mode: c++
// c-basic-offset: 4
// tab-width: 4
// End:
// vim: set ft=cpp et ts=4 sw=4:
