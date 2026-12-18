#include "pins_h8510.h"
#include "pins_h8500_engine.h"

namespace debugger {
namespace h8500 {
template struct PinsH8500Engine<h8510::Signals>;
}  // namespace h8500

namespace h8510 {

void PinsH8510::resetBusPins() {
    static constexpr uint8_t PINS_INPUT[] = {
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
    };
    pinsMode(PINS_INPUT, sizeof(PINS_INPUT), INPUT);
    pinMode(PIN_ASEL1, OUTPUT);
    digitalWriteFast(PIN_ASEL1, LOW);
    pinMode(PIN_LWR, INPUT_PULLUP);
}

}  // namespace h8510
}  // namespace debugger

// Local Variables:
// mode: c++
// c-basic-offset: 4
// tab-width: 4
// End:
// vim: set ft=cpp et ts=4 sw=4:
