#ifndef __SIGNALS_H8510_H__
#define __SIGNALS_H8510_H__

#include "mems_h8500.h"
#include "signals_h8500.h"

namespace debugger {
namespace h8510 {

// A cycle on the 16-bit bus: a read moves the aligned pair, a write the
// pair or the byte its strobe selects, the even byte on D8-D15.
struct Signals final : SignalsBase<Signals, h8500::SignalsH8500> {
    // The bytes one cycle can move, from busAddr().
    static constexpr uint_fast8_t BUS_BYTES = 2;
    static uint32_t busAddr(uint32_t addr) { return addr & ~UINT32_C(1); }

    // The address, valid from T1 through T3: on-chip accesses never show
    // #AS, so every cycle seen is external.
    void getAddr();
    void getData() { data = busRead(D16); }
    // Read data in two steps: into the port while it is still an input,
    // then the port driving it.
    void stageData() const { busWrite(D16, data); }
    void driveData() const { busMode(D16, OUTPUT); }
    void inputMode() const { busMode(D16, INPUT); }
    void print() const;

    // #HWR and #LWR together: the aligned word.
    bool wordWrite() const { return (strobes() & (HWR | LWR)) == 0; }
    // The byte a byte write moves: the even address's on D8-D15.
    uint8_t lane() const { return (addr & 1) ? data : data >> 8; }
    // A device's byte on both lanes, whichever the CPU takes.
    static uint16_t lanes(uint8_t v) { return static_cast<uint16_t>(v) << 8 | v; }
    // Memory's aligned pair, which serves a byte or a word read alike.
    static uint16_t readBus(const h8500::MemsH8500 *mems, uint32_t addr) {
        return mems->read_bus(busAddr(addr));
    }
};

}  // namespace h8510
}  // namespace debugger
#endif /* __SIGNALS_H8510_H__ */

// Local Variables:
// mode: c++
// c-basic-offset: 4
// tab-width: 4
// End:
// vim: set ft=cpp et ts=4 sw=4:
