#include "pins_h8536.h"
#include "pins_h8500_engine.h"

namespace debugger {
namespace h8500 {
template struct PinsH8500Engine<h8536::Signals>;
}  // namespace h8500

namespace h8536 {

void PinsH8536::resetBusPins() {
    static constexpr uint8_t PINS_INPUT[] = {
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
    };
    pinsMode(PINS_INPUT, sizeof(PINS_INPUT), INPUT);
    // Open: pulled up, so CNTL reads it negated.
    pinMode(PIN_LWR, INPUT_PULLUP);
}

}  // namespace h8536
}  // namespace debugger

// Local Variables:
// mode: c++
// c-basic-offset: 4
// tab-width: 4
// End:
// vim: set ft=cpp et ts=4 sw=4:
