#include "identity.h"

#include "pins_h8510.h"

namespace debugger {
namespace h8510 {

Pins *instance() {
    return new PinsH8510();
}

TARGET_OVERLAY(h8500);

const struct Identity H8510{H8_510.name, instance, overlay};

}  // namespace h8510
}  // namespace debugger

// Local Variables:
// mode: c++
// c-basic-offset: 4
// tab-width: 4
// End:
// vim: set ft=cpp et ts=4 sw=4:
