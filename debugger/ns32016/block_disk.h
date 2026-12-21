#ifndef __BLOCK_DISK_H__
#define __BLOCK_DISK_H__

#include "device.h"
#include "disk_drives.h"
#include "mems.h"

namespace debugger {
namespace ns32016 {

/**
 * A paravirtual disk of 512-byte blocks for NetBSD, with four drives of SD
 * card images. A COMMAND write moves COUNT blocks to or from DMA while the
 * CPU waits. Registers of more than a byte are little-endian.
 *
 *   +0 UNIT     0-3
 *   +1 COMMAND  write: 1 reads blocks, 2 writes them
 *               read: the last command's status, 0 when it succeeded
 *   +2 COUNT    blocks, 1-255
 *   +3 MOUNTED  read: bit n is set when drive n has its image
 *   +4 BLOCK    the first one, 32 bits
 *   +8 DMA      physical address, 24 bits
 *   +C SIZE     read: blocks on the drive, 32 bits
 */
struct BlockDisk final : Device, DiskDrives {
    static constexpr uint8_t DRIVES = 4;

    BlockDisk(const Mems *mems);

    const char *name() const override { return "DISK"; }
    const char *description() const override { return "block disk"; }
    void print() const override { printDrives(); }
    void reset() override;
    bool loop() override { return false; }
    bool isSelected(uint32_t addr) const override {
        return _enabled && (addr & ~15) == _base_addr;
    }
    void setBaseAddr(uint32_t addr) override { _base_addr = addr & ~15; }
    uint32_t baseAddr() const override { return _base_addr; }
    uint16_t read(uint32_t addr) override { return peek(addr); }
    uint16_t peek(uint32_t addr) const override;
    void write(uint32_t addr, uint16_t data) override;

    // Turns the disk on.
    Mounted mount(const char *name, const char *path) override;
    // |path|'s d0.dsk to d3.dsk, such as netbsd20d0.dsk beside netbsd20.hex.
    void mountBeside(const char *path) override;

protected:
    // bd0-bd3
    const char *unitName(uint8_t unit) const override;
    uint8_t unitOf(const char *name) const override;
    // Only an image of a format's very size, so SIZE tells the truth.
    bool place(uint8_t unit, uint32_t bytes, const DiskGeometry *&format,
            uint32_t &offset) const override;

private:
    DiskUnit _drives[DRIVES];
    const Mems *const _mems;
    uint32_t _base_addr = 0;
    uint32_t _block = 0;
    uint32_t _dma = 0;
    uint8_t _unit = 0;
    uint8_t _blocks = 1;
    uint8_t _status = 0;

    void command(uint8_t command);
    bool transfer(bool toDisk);
};

}  // namespace ns32016
}  // namespace debugger
#endif /* __BLOCK_DISK_H__ */

// Local Variables:
// mode: c++
// c-basic-offset: 4
// tab-width: 4
// End:
// vim: set ft=cpp et ts=4 sw=4:
