#ifndef __DEVS_NS32016_H__
#define __DEVS_NS32016_H__

#include "block_disk.h"
#include "devs.h"
#include "mc6850.h"
#include "tick.h"

namespace debugger {
namespace ns32016 {

/**
 * The MMU as the I command has it. The CPU takes the translated bus or the
 * normal one only as its reset ends, so the next R makes the change.
 */
struct MmuSwitch final : Device {
    const char *name() const override { return "MMU"; }
    const char *description() const override { return "4 KB pages"; }
    void print() const override;
    void reset() override {}
    bool loop() override { return false; }
    void enable(bool enabled) override;
    bool isSelected(uint32_t) const override { return false; }
    uint32_t baseAddr() const override { return 0xFFFC40; }
    // The bus the CPU took.
    void setLive(bool live) { _live = live; }

private:
    bool _live = false;
};

/**
 * The MC6850 ACIA near the top, clear of the interrupt acknowledge
 * addresses FFFE00/FFFF00: control/status at the even byte (AD0-AD7), data
 * at the odd one (AD8-AD15). After it a second ACIA on the third USB serial
 * for the network, the tick timer and the disk. They share #INT.
 */
struct DevsNs32016 final : Devs {
    static constexpr uint32_t ACIA_ADDR = 0xFFFC00;
    static constexpr uint32_t ACIA2_ADDR = 0xFFFC04;
    static constexpr uint32_t TICK_ADDR = 0xFFFC10;
    static constexpr uint32_t DISK_ADDR = 0xFFFC20;

    DevsNs32016(const Mems *mems);
    ~DevsNs32016();

    void begin() override;
    void reset() override;
    bool loopDevices() override;
    // Inline for the bus cycles.
    bool isSelected(uint32_t addr) const override {
        return addr >= ACIA_ADDR &&
               (_acia->isSelected(addr) || _disk->isSelected(addr) ||
                       _tick->isSelected(addr) ||
                       (_acia2 && _acia2->isSelected(addr)));
    }
    uint16_t read(uint32_t addr) const override;
    void write(uint32_t addr, uint16_t data) const override;

    Device *parseDevice(const char *name) const override;
    void enableDevice(Device *dev) override;
    void printDevices() const override;
    Disk *disk() const override { return _disk; }
    BlockDisk *blocks() const { return _disk; }
    MmuSwitch *mmu() const { return _mmu; }

private:
    Mc6850 *const _acia;
    Mc6850 *const _acia2;  // nullptr without AuxLine
    Tick *const _tick;
    BlockDisk *const _disk;
    MmuSwitch *const _mmu;
};

}  // namespace ns32016
}  // namespace debugger
#endif /* __DEVS_NS32016_H__ */

// Local Variables:
// mode: c++
// c-basic-offset: 4
// tab-width: 4
// End:
// vim: set ft=cpp et ts=4 sw=4:
