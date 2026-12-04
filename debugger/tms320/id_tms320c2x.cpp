#include "identity.h"

#include "pins_tms320c2x.h"

namespace debugger {
namespace tms320c2x {

Pins *instance() {
    return new PinsTms320C2X();
}

TARGET_OVERLAY(tms320);

const struct Identity TMS320C2X{"TMS320C2X", instance, overlay};

}  // namespace tms320c2x
}  // namespace debugger

// Local Variables:
// mode: c++
// c-basic-offset: 4
// tab-width: 4
// End:
// vim: set ft=cpp et ts=4 sw=4:
