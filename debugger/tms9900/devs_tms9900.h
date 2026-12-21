#ifndef __DEVS_TMS9900_H__
#define __DEVS_TMS9900_H__

#include "devs.h"
#include "mc6850.h"

#define ACIA_BASE 0x0080

namespace debugger {
namespace tms9900 {

struct DevsTms9900 final : Devs {
    DevsTms9900();
    ~DevsTms9900();

    void begin() override;
    void reset() override;
    bool loopDevices() override;
    // Inline for the bus cycles: Mc6850 is final.
    bool isSelected(uint32_t addr) const override {
        return _acia->isSelected(addr);
    }
    uint16_t read(uint32_t addr) const override;
    void write(uint32_t addr, uint16_t data) const override;

    Device *parseDevice(const char *name) const override;
    void enableDevice(Device *dev) override;
    void printDevices() const override;

private:
    Mc6850 *const _acia;
};

}  // namespace tms9900
}  // namespace debugger
#endif /* __DEVS_TMS9900_H__ */

// Local Variables:
// mode: c++
// c-basic-offset: 4
// tab-width: 4
// End:
// vim: set ft=cpp et ts=4 sw=4:
