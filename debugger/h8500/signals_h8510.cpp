#include "char_buffer.h"
#include "debugger.h"
#include "pins_h8510.h"

namespace debugger {
namespace h8510 {

// The address through the muxes, ASEL1:ASEL0 stepped in gray order 00, 01,
// 11, 10 so one select line changes at a time; it rests at 00.
void Signals::getAddr() {
    const auto sel00 = nibbles();  // A0-A3, A16-A19
    digitalWriteFast(PIN_ASEL0, HIGH);
    delayNanoseconds(h8500::asel_delay_ns);
    const auto sel01 = nibbles();  // A4-A7, A20-A23
    digitalWriteFast(PIN_ASEL1, HIGH);
    delayNanoseconds(h8500::asel_delay_ns);
    const auto sel11 = nibbles();  // A8-A11
    digitalWriteFast(PIN_ASEL0, LOW);
    delayNanoseconds(h8500::asel_delay_ns);
    const auto sel10 = nibbles();  // A12-A15
    digitalWriteFast(PIN_ASEL1, LOW);
    addr = (sel00 & 0xF) | (sel01 & 0xF) << 4 | (sel11 & 0xF) << 8 |
           (sel10 & 0xF) << 12 | (sel00 >> 4) << 16 | (sel01 >> 4) << 20;
}

void Signals::print() const {
#ifdef PROFILE_CYCLES
    // slot, and inject/capture flags
    cli.print(readMemory() ? ' ' : 'i');
    cli.print(writeMemory() ? ' ' : 'c');
    cli.print(' ');
    cli.printDec(pos(), -4);
#endif
    //                              01234567890123456789012
#ifdef PROFILE_CYCLES
    // The raw strobes as #AS opened the cycle and once they settled.
    static constexpr char line[] = "R A=xxxxxx D=xxxx c=xx c=xx";
#else
    static constexpr char line[] = "R A=xxxxxx D=xxxx";
#endif
    auto &buffer = Cycles::buffer();
    buffer.set(line);
    buffer[0] = read() ? 'R' : 'W';
    buffer.hex24(4, addr);
    // Columns 13-14 show D8-D15, the even byte; columns 15-16 D0-D7. A
    // read shows the aligned pair it was served.
    if (read() || wordWrite()) {
        buffer.hex16(13, data);
    } else if (addr & 1) {
        buffer[13] = buffer[14] = ' ';
        buffer.hex8(15, data);
    } else {
        buffer.hex8(13, data >> 8);
        buffer[15] = buffer[16] = ' ';
    }
#ifdef PROFILE_CYCLES
    buffer.hex8(20, cntl());
    buffer.hex8(25, strobes());
#endif
    cli.println(buffer);
}

}  // namespace h8510
}  // namespace debugger

// Local Variables:
// mode: c++
// c-basic-offset: 4
// tab-width: 4
// End:
// vim: set ft=cpp et ts=4 sw=4:
