#ifndef __PINS_H8510_H__
#define __PINS_H8510_H__

// D0-D15 on P10-P27.
#define PORT_D16 6    /* GPIO6 */
#define D16_gp 16     /* P6.16-P6.31 */
#define D16_gm 0xFFFF /* P6.16-P6.31 */
#define D16_vp 0      /* D0-D15 */
#define PIN_D0 19     /* P6.16 */
#define PIN_D1 18     /* P6.17 */
#define PIN_D2 14     /* P6.18 */
#define PIN_D3 15     /* P6.19 */
#define PIN_D4 40     /* P6.20 */
#define PIN_D5 41     /* P6.21 */
#define PIN_D6 17     /* P6.22 */
#define PIN_D7 16     /* P6.23 */
#define PIN_D8 22     /* P6.24 */
#define PIN_D9 23     /* P6.25 */
#define PIN_D10 20    /* P6.26 */
#define PIN_D11 21    /* P6.27 */
#define PIN_D12 38    /* P6.28 */
#define PIN_D13 39    /* P6.29 */
#define PIN_D14 26    /* P6.30 */
#define PIN_D15 27    /* P6.31 */
// Two 74HCS153 and a 74AHCT157 on P30-P37, selected by ASEL1:ASEL0 -- 00
// A0-A3 and A16-A19, 01 A4-A7 and A20-A23, 11 A8-A11 and A20-A23, 10
// A12-A15 and A16-A19.
#define PIN_ASEL1 30  /* P8.23 */

#include "pins_h8500.h"
#include "signals_h8510.h"

namespace debugger {
namespace h8510 {

// HD6415108 (H8/510 Hardware Manual) in mode 4, 16-bit bus and A0-A23:
// WCR H'FF14, IRQCR H'FF1D bit 0 -- Appendix B; section 5's text has
// H'FFFD, the external I/O area -- and RFSHCR H'FED8 (section 12.2). ø
// 0.5-10 MHz.
constexpr h8500::ChipH8500 H8_510{"H8/510", "H8/510", 0xFFFFFF, 0xFF14, 0xFF1D,
        0, 0xFED8, 1000000, 20000000};

struct PinsH8510 final : h8500::PinsH8500Engine<Signals> {
    PinsH8510() : PinsH8500Engine(H8_510) {}

private:
    void resetBusPins() override;
};

}  // namespace h8510

namespace h8500 {
extern template struct PinsH8500Engine<h8510::Signals>;
}  // namespace h8500
}  // namespace debugger
#endif /* __PINS_H8510_H__ */

// Local Variables:
// mode: c++
// c-basic-offset: 4
// tab-width: 4
// End:
// vim: set ft=cpp et ts=4 sw=4:
