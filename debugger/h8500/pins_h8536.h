#ifndef __PINS_H8536_H__
#define __PINS_H8536_H__

// D0-D7 on P10-P17 and A0-A7 on P20-P27 share GPIO6, so the data bus
// drives the low half only.
#define PORT_D8 6    /* GPIO6 */
#define D8_gp 16     /* P6.16-P6.23 */
#define D8_gm 0xFF   /* P6.16-P6.23 */
#define D8_vp 0      /* D0-D7 */
#define PORT_AL 6    /* GPIO6 */
#define AL_gp 24     /* P6.24-P6.31 */
#define AL_gm 0xFF   /* P6.24-P6.31 */
#define AL_vp 0      /* A0-A7 */
#define PIN_D0 19    /* P6.16 */
#define PIN_D1 18    /* P6.17 */
#define PIN_D2 14    /* P6.18 */
#define PIN_D3 15    /* P6.19 */
#define PIN_D4 40    /* P6.20 */
#define PIN_D5 41    /* P6.21 */
#define PIN_D6 17    /* P6.22 */
#define PIN_D7 16    /* P6.23 */
#define PIN_AL0   22    /* P6.24 */
#define PIN_AL1   23    /* P6.25 */
#define PIN_AL2   20    /* P6.26 */
#define PIN_AL3   21    /* P6.27 */
#define PIN_AL4   38    /* P6.28 */
#define PIN_AL5   39    /* P6.29 */
#define PIN_AL6   26    /* P6.30 */
#define PIN_AL7   27    /* P6.31 */
// A 74AHCT157 on P30-P33 selected by ASEL0, 0 A8-A11 and 1 A16-A19, and
// A12-A15 on P34-P37. #HWR's pin is #WR, the only write strobe; #LWR's
// pin is open.

#include "pins_h8500.h"
#include "signals_h8536.h"

namespace debugger {
namespace h8536 {

// HD6435368 (H8/534, H8/536 Hardware Manual) in mode 3, 8-bit bus and
// A0-A19, the mask ROM off: WCR H'FF10, SYSCR1 H'FEFC bit 5. ø 2-10 MHz
// suits both the R (0.5-10) and S (2-16) masks.
constexpr h8500::ChipH8500 H8_536{"H8/536", "H8/530", 0xFFFFF, 0xFF10, 0xFEFC,
        5, 0, 4000000, 20000000};

struct PinsH8536 final : h8500::PinsH8500Engine<Signals> {
    PinsH8536() : PinsH8500Engine(H8_536) {}

private:
    void resetBusPins() override;
};

}  // namespace h8536

namespace h8500 {
extern template struct PinsH8500Engine<h8536::Signals>;
}  // namespace h8500
}  // namespace debugger
#endif /* __PINS_H8536_H__ */

// Local Variables:
// mode: c++
// c-basic-offset: 4
// tab-width: 4
// End:
// vim: set ft=cpp et ts=4 sw=4:
