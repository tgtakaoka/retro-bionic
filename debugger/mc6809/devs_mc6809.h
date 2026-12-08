#ifndef __DEVS_MC6809_H__
#define __DEVS_MC6809_H__

#include "devs.h"
#include "mc6850.h"
#include "mmu_mc6829.h"
#include "ram_disk.h"
#include "tick.h"

namespace debugger {
namespace mc6809 {

// The I/O page DF00-DFFF: the MC6850 ACIA at DF00, a second, ACIA2, on
// the Teensy's third USB serial at DF04, the tick timer at DF08 and the
// RAM disk at DF10. Each raises IRQ or FIRQ by the name a program gives
// it, 0F8H or 0F6H, on the one line they share. With the MC6829s on the
// board, the page moves to physical $1FFF00, FF00 of the top 8 KB.
struct DevsMc6809 final : Devs {
    static constexpr uint32_t IO_BASE = 0xDF00;
    static constexpr uint32_t IO_BASE_MMU = 0x1FFF00;
    static constexpr uint32_t ACIA_BASE = 0x00;
    static constexpr uint32_t ACIA2_BASE = 0x04;
    static constexpr uint32_t TICK_BASE = 0x08;
    static constexpr uint32_t DISK_BASE = 0x10;
    // The devices' span from the base.
    static constexpr uint16_t IO_SIZE = 0x20;
    // Physical pages below the 128 KB in DMAMEM, in EXTMEM.
    static constexpr uint16_t EXT_PAGES = 0x3C0;

    DevsMc6809();
    ~DevsMc6809();

    void begin() override;
    void reset() override;
    bool loopDevices() override;
    void setIdle(bool idle) override;
    // Inline through the final devices: the bus loop asks every cycle.
    bool isSelected(uint32_t addr) const override {
        return _acia->isSelected(addr) || _tick->isSelected(addr) ||
               _disk->isSelected(addr) ||
               (_acia2 && _acia2->isSelected(addr));
    }
    uint16_t read(uint32_t addr) const override;
    void write(uint32_t addr, uint16_t data) const override;
    // Whether any device still requests interrupt |name|.
    bool requesting(uint8_t name) const {
        return _acia->vector() == name || _tick->requesting(name) ||
               _disk->requesting(name) ||
               (_acia2 && _acia2->vector() == name);
    }

    Device *parseDevice(const char *name) const override;
    void enableDevice(Device *dev) override;
    void disableDevice(Device *dev) override;
    void printDevices() const override;
    Disk *disk() const override { return _disk; }
    MmuMc6829 &mmu() const { return *_mmu; }

private:
    Mc6850 *const _acia;
    Mc6850 *const _acia2;  // nullptr without AuxLine
    Tick *const _tick;
    RamDisk *const _disk;
    MmuMc6829 *const _mmu;

    void setIoBase(uint32_t base);
};

}  // namespace mc6809
}  // namespace debugger
#endif

// Local Variables:
// mode: c++
// c-basic-offset: 4
// tab-width: 4
// End:
// vim: set ft=cpp et ts=4 sw=4:
