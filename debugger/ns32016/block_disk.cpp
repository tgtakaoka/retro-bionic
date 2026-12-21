#include "block_disk.h"
#include <string.h>
#include <strings.h>
#include "debugger.h"
#include "watchdog.h"

namespace debugger {
namespace ns32016 {

namespace {
constexpr uint8_t UNIT = 0;
constexpr uint8_t COMMAND = 1;
constexpr uint8_t COUNT = 2;
constexpr uint8_t MOUNTED = 3;
constexpr uint8_t BLOCK = 4;
constexpr uint8_t DMA = 8;
constexpr uint8_t SIZE = 12;

constexpr uint8_t CMD_READ = 1;
constexpr uint8_t CMD_WRITE = 2;

constexpr uint8_t ST_OK = 0;
constexpr uint8_t ST_ERROR = 1;

constexpr uint16_t BLOCK_BYTES = 512;
// The devices' page: no memory for a program.
constexpr uint32_t DMA_END = 0xFFF000;

const DiskGeometry FORMATS[] = {
        {"hd16", 128, 1, 256, BLOCK_BYTES, 0, 0},
        {"hd32", 256, 1, 256, BLOCK_BYTES, 0, 0},
        {"hd64", 256, 2, 256, BLOCK_BYTES, 0, 0},
        {"hd128", 256, 4, 256, BLOCK_BYTES, 0, 0},
};
constexpr uint8_t FORMAT_COUNT = sizeof(FORMATS) / sizeof(FORMATS[0]);

uint32_t setByte(uint32_t value, uint8_t byte, uint8_t data) {
    const auto shift = byte * 8;
    return (value & ~(uint32_t(0xFF) << shift)) | (uint32_t(data) << shift);
}
}  // namespace

BlockDisk::BlockDisk(const Mems *mems)
    : DiskDrives(_drives, DRIVES, FORMATS, FORMAT_COUNT), _mems(mems) {}

const char *BlockDisk::unitName(uint8_t unit) const {
    static constexpr const char *NAMES[DRIVES] = {"bd0", "bd1", "bd2", "bd3"};
    return unit < DRIVES ? NAMES[unit] : "";
}

uint8_t BlockDisk::unitOf(const char *name) const {
    for (uint8_t unit = 0; unit < DRIVES; ++unit) {
        if (strcasecmp(name, unitName(unit)) == 0)
            return unit;
    }
    return DRIVES;
}

bool BlockDisk::place(uint8_t, uint32_t bytes, const DiskGeometry *&format,
        uint32_t &offset) const {
    offset = 0;
    for (const auto &f : FORMATS) {
        if (bytes == f.bytes()) {
            format = &f;
            return true;
        }
    }
    return false;
}

Disk::Mounted BlockDisk::mount(const char *name, const char *path) {
    const auto mounted = DiskDrives::mount(name, path);
    if (mounted == MOUNT_OK)
        enable(true);
    return mounted;
}

void BlockDisk::mountBeside(const char *path) {
    const auto dot = strrchr(path, '.');
    const auto slash = strrchr(path, '/');
    const size_t stem = (dot && dot > slash) ? dot - path : strlen(path);
    char name[64];
    for (uint8_t d = 0; d < DRIVES; ++d) {
        if (stem + sizeof("d0.dsk") > sizeof(name)) {
            unmountUnit(d);
            continue;
        }
        memcpy(name, path, stem);
        name[stem] = 'd';
        name[stem + 1] = '0' + d;
        strcpy(name + stem + 2, ".dsk");
        if (mountUnit(d, name) == MOUNT_BAD_SIZE) {
            cli.print(name);
            cli.println(": no disk format of its size");
        }
    }
    enable(anyMounted());
}

void BlockDisk::reset() {
    _unit = 0;
    _blocks = 1;
    _block = _dma = 0;
    _status = ST_OK;
}

uint16_t BlockDisk::peek(uint32_t addr) const {
    const uint8_t reg = addr - _base_addr;
    if (reg >= SIZE) {
        const auto size = _unit < DRIVES ? unit(_unit).lsns() : 0;
        return (size >> ((reg - SIZE) * 8)) & 0xFF;
    }
    if (reg >= DMA)
        return (_dma >> ((reg - DMA) * 8)) & 0xFF;
    if (reg >= BLOCK)
        return (_block >> ((reg - BLOCK) * 8)) & 0xFF;
    switch (reg) {
    case UNIT:
        return _unit;
    case COMMAND:
        return _status;
    case COUNT:
        return _blocks;
    default: {  // MOUNTED
        uint8_t bits = 0;
        for (uint8_t d = 0; d < DRIVES; ++d) {
            if (unit(d).mounted())
                bits |= 1 << d;
        }
        return bits;
    }
    }
}

void BlockDisk::write(uint32_t addr, uint16_t data) {
    const uint8_t reg = addr - _base_addr;
    if (reg >= SIZE)
        return;
    if (reg >= DMA) {
        _dma = setByte(_dma, reg - DMA, data) & 0xFFFFFF;
    } else if (reg >= BLOCK) {
        _block = setByte(_block, reg - BLOCK, data);
    } else if (reg == UNIT) {
        _unit = data;
    } else if (reg == COUNT) {
        _blocks = data;
    } else if (reg == COMMAND) {
        command(data);
    }
}

void BlockDisk::command(uint8_t command) {
    const auto known = command == CMD_READ || command == CMD_WRITE;
    _status = known && transfer(command == CMD_WRITE) ? ST_OK : ST_ERROR;
    // Drain the copy's buffered stores into target memory: left queued,
    // they stall the next cycle's pin sample.
    asm volatile("dsb" ::: "memory");
}

bool BlockDisk::transfer(bool toDisk) {
    const uint32_t bytes = _blocks * BLOCK_BYTES;
    if (_unit >= DRIVES || _blocks == 0 || _dma + bytes > DMA_END)
        return false;
    auto &drive = unit(_unit);
    const auto lsns = drive.lsns();
    if (_block >= lsns || _blocks > lsns - _block)
        return false;
    const auto buffer = DiskUnit::buffer();
    auto addr = _dma;
    for (uint32_t n = 0; n < _blocks; ++n) {
        Watchdog::feed();
        if (toDisk) {
            for (auto i = 0U; i < BLOCK_BYTES; ++i)
                buffer[i] = _mems->read_byte(addr + i);
            if (!drive.write(_block + n))
                return false;
        } else {
            if (!drive.read(_block + n))
                return false;
            for (auto i = 0U; i < BLOCK_BYTES; ++i)
                _mems->write_byte(addr + i, buffer[i]);
            _mems->writeBack(addr, BLOCK_BYTES);
        }
        addr += BLOCK_BYTES;
    }
    return !toDisk || drive.flush();
}

}  // namespace ns32016
}  // namespace debugger

// Local Variables:
// mode: c++
// c-basic-offset: 4
// tab-width: 4
// End:
// vim: set ft=cpp et ts=4 sw=4:
