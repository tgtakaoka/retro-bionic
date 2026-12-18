#include "char_buffer.h"
#include "debugger.h"
#include "pins_h8536.h"

namespace debugger {
namespace h8536 {

// A0-A7 and A12-A15 come direct, A8-A11 and A16-A19 behind ASEL0, which
// rests at 0.
void Signals::getAddr() {
    const auto low = busRead(AL);
    const auto mid = nibbles();  // A8-A11, A12-A15
    digitalWriteFast(PIN_ASEL0, HIGH);
    delayNanoseconds(h8500::asel_delay_ns);
    const auto high = nibbles() & 0xF;  // A16-A19
    digitalWriteFast(PIN_ASEL0, LOW);
    addr = low | mid << 8 | high << 16;
}

void Signals::print() const {
#ifdef PROFILE_CYCLES
    // slot, and inject/capture flags
    cli.print(readMemory() ? ' ' : 'i');
    cli.print(writeMemory() ? ' ' : 'c');
    cli.print(' ');
    cli.printDec(pos(), -4);
#endif
    //                              012345678901234567890
#ifdef PROFILE_CYCLES
    // The raw strobes as #AS opened the cycle and once they settled.
    static constexpr char line[] = "R A=xxxxxx D=xx   c=xx c=xx";
#else
    static constexpr char line[] = "R A=xxxxxx D=xx  ";
#endif
    auto &buffer = Cycles::buffer();
    buffer.set(line);
    buffer[0] = read() ? 'R' : 'W';
    buffer.hex24(4, addr);
    buffer.hex8(13, data);
#ifdef PROFILE_CYCLES
    buffer.hex8(20, cntl());
    buffer.hex8(25, strobes());
#endif
    cli.println(buffer);
}

}  // namespace h8536
}  // namespace debugger

// Local Variables:
// mode: c++
// c-basic-offset: 4
// tab-width: 4
// End:
// vim: set ft=cpp et ts=4 sw=4:
