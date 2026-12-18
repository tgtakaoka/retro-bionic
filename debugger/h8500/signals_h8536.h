#ifndef __SIGNALS_H8536_H__
#define __SIGNALS_H8536_H__

#include "mems_h8500.h"
#include "signals_h8500.h"

namespace debugger {
namespace h8536 {

// A cycle on the 8-bit bus: one byte, at its own address.
struct Signals final : SignalsBase<Signals, h8500::SignalsH8500> {
    // The bytes one cycle can move, from busAddr().
    static constexpr uint_fast8_t BUS_BYTES = 1;
    static uint32_t busAddr(uint32_t addr) { return addr; }

    // The address, valid from T1 through T3: on-chip accesses never show
    // #AS, so every cycle seen is external.
    void getAddr();
    void getData() { data = busRead(D8); }
    // Read data in two steps: into the port while it is still an input,
    // then the port driving it. busWrite() touches only the data bits, so
    // A0-A7 stay inputs.
    void stageData() const { busWrite(D8, data); }
    void driveData() const { busMode(D8, OUTPUT); }
    void inputMode() const { busMode(D8, INPUT); }
    void print() const;

    static constexpr bool wordWrite() { return false; }
    uint8_t lane() const { return data; }
    static uint16_t lanes(uint8_t v) { return v; }
    static uint16_t readBus(const h8500::MemsH8500 *mems, uint32_t addr) {
        return mems->read(addr);
    }
};

}  // namespace h8536
}  // namespace debugger
#endif /* __SIGNALS_H8536_H__ */

// Local Variables:
// mode: c++
// c-basic-offset: 4
// tab-width: 4
// End:
// vim: set ft=cpp et ts=4 sw=4:
