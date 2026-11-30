#ifndef __RP_H__
#define __RP_H__

#include "device.h"
#include "disk_drives.h"
#include "mems.h"
#include "rh70.h"

namespace debugger {
namespace pdp11 {

/**
 * An RH70 Massbus controller with two RP06 drives, hp0 and hp1: its 22
 * registers from 176700, vector 254 at level 5. The packs are image files
 * on the SD card, each an RP06's 340670 blocks: O mounts one, and L
 * mounts x.dsk as hp0 and x1.dsk as hp1 beside the x.hex it loaded. A
 * transfer is done whole within the write that starts it; DONE, a seek's
 * attention and the interrupt follow on the next service.
 */
struct Rp final : Device, DiskDrives, Rh70Host {
    static constexpr uint8_t DRIVES = Rh70::DRIVES;
    // The interrupt's name, its vector; level 5.
    static constexpr uint8_t VECTOR = 0254;

    Rp(const Mems *mems);

    const char *name() const override;
    const char *description() const override;
    void print() const override;
    void reset() override;
    bool loop() override;
    void enable(bool enabled) override;
    bool isSelected(uint32_t addr) const override {
        return _enabled && addr >= _base_addr &&
               addr < _base_addr + Rh70::SIZE;
    }
    void setBaseAddr(uint32_t addr) override { _base_addr = addr & ~1; }
    uint32_t baseAddr() const override { return _base_addr; }
    uint16_t read(uint32_t addr) override;
    uint16_t peek(uint32_t addr) const override;
    void write(uint32_t addr, uint16_t data) override;
    void writeByte(uint32_t addr, uint8_t data);

    void mountBeside(const char *path) override;
    void unmountAll();
    // Whether it requests an interrupt.
    bool requesting() const { return _request; }
    // The CPU took the interrupt.
    void acknowledge();

    // Rh70Host
    bool online(uint8_t drive) const override {
        return unit(drive).mounted();
    }
    bool transfer(uint8_t drive, uint32_t lbn, uint32_t addr, uint32_t bytes,
            bool toDisk) override;

protected:
    // hp0, hp1
    const char *unitName(uint8_t unit) const override;
    uint8_t unitOf(const char *name) const override;
    // Only a whole RP06 pack: its size tells it from the other disks.
    bool place(uint8_t unit, uint32_t bytes, const DiskGeometry *&format,
            uint32_t &offset) const override;

private:
    DiskUnit _drives[DRIVES];
    const Mems *const _mems;
    Rh70 _rh70;
    uint32_t _base_addr = 0;
    bool _request = false;

    // Follows the controller's interrupt request.
    void update();
};

}  // namespace pdp11
}  // namespace debugger
#endif /* __RP_H__ */

// Local Variables:
// mode: c++
// c-basic-offset: 4
// tab-width: 4
// End:
// vim: set ft=cpp et ts=4 sw=4:
