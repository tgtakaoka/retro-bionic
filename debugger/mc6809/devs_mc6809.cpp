#include "devs_mc6809.h"
#include <strings.h>
#include "mems.h"

namespace debugger {
namespace mc6809 {

namespace {
// The RAM disk's formats, NitrOS-9's RBF disks of 256-byte sectors: a
// 35-track CoCo .dsk, which any image up to its size mounts as, and hard
// disks of 16384 and 32768 sectors, images of exactly that size.
const DiskGeometry RBF_FORMATS[] = {
        {"coco35", 35, 1, 18, 256, 0, 0},
        {"os9-4m", 64, 1, 256, 256, 0, 0},
        {"os9-8m", 128, 1, 256, 256, 0, 0},
};

// $1F0000-$1FFFFF and $1E0000-$1EFFFF in DMAMEM, the rest in EXTMEM.
uint8_t *hostPage(uint16_t page) {
    constexpr auto SIZE = Mc6829::PAGE_SIZE;
    constexpr uint16_t TOP = Mc6829::RESET_PAGE + 1 - 0x10000 / SIZE;
    if (page >= TOP)
        return DmaMemory::byteAt((page - TOP) * SIZE);
    if (page >= DevsMc6809::EXT_PAGES)
        return DmaMemory::byteAt(0x10000 + (page - DevsMc6809::EXT_PAGES) * SIZE);
    return ExtMemory::extArea(0, DevsMc6809::EXT_PAGES * SIZE).base + page * SIZE;
}

const MmuMc6829 *theMmu;

// The disk's DMA: logical addresses without the MMUs, physical ones with
// them, unbroken to the end of the run of pages hostPage() lays out
// together.
uint8_t *memoryAt(uint32_t addr, uint32_t &len) {
    uint32_t end;
    if (!theMmu->isEnabled()) {
        addr &= 0xFFFF;  // 64 KB: no ADDRX, nor a transfer's carry past FFFF
        end = 0x10000;
    } else if (addr < DevsMc6809::EXT_PAGES * Mc6829::PAGE_SIZE) {
        end = DevsMc6809::EXT_PAGES * Mc6829::PAGE_SIZE;
    } else {
        end = (addr & ~0xFFFFUL) + 0x10000;
        if (end > 0x200000)
            end = 0x200000;
    }
    if (addr >= end)
        return nullptr;
    if (len > end - addr)
        len = end - addr;
    if (!theMmu->isEnabled())
        return DmaMemory::byteAt(addr);
    return hostPage(addr / Mc6829::PAGE_SIZE) + (addr & MmuMc6829::PAGE_MASK);
}
}  // namespace

DevsMc6809::DevsMc6809()
    : _acia(new Mc6850()),
#if defined(AuxLine)
      _acia2(new Mc6850("ACIA2", AuxLine)),
#else
      _acia2(nullptr),
#endif
      _tick(new Tick()),
      _disk(new RamDisk(RBF_FORMATS, 3, memoryAt)),
      _mmu(new MmuMc6829(hostPage, IO_BASE_MMU / Mc6829::PAGE_SIZE,
              IO_BASE / Mc6829::PAGE_SIZE)) {
    theMmu = _mmu;
    setIoBase(IO_BASE);
}

void DevsMc6809::setIoBase(uint32_t base) {
    _acia->setBaseAddr(base + ACIA_BASE);
    if (_acia2)
        _acia2->setBaseAddr(base + ACIA2_BASE);
    _tick->setBaseAddr(base + TICK_BASE);
    _disk->setBaseAddr(base + DISK_BASE);
}

DevsMc6809::~DevsMc6809() {
    delete _acia;
    delete _acia2;
    delete _tick;
    delete _disk;
    delete _mmu;
}

void DevsMc6809::reset() {
    _acia->reset();
    if (_acia2)
        _acia2->reset();
    _tick->reset();
    _disk->reset();
    _mmu->reset();
}

// The disk turns on as its images mount.
void DevsMc6809::begin() {
    _acia->enable(true);
    if (_acia2)
        _acia2->enable(true);
    _tick->enable(true);
}

bool DevsMc6809::loopDevices() {
    _tick->loop();
    _disk->loop();
    if (_acia2)
        _acia2->loop();
    return _acia->loop();
}

// A halt lets a transfer in flight end, so the cache is whole for the
// sync that follows.
void DevsMc6809::setIdle(bool idle) {
    if (idle)
        _disk->settle();
}

uint16_t DevsMc6809::read(uint32_t addr) const {
    if (_disk->isSelected(addr))
        return _disk->read(addr);
    if (_tick->isSelected(addr))
        return _tick->read(addr);
    if (_acia2 && _acia2->isSelected(addr))
        return _acia2->read(addr);
    return _acia->read(addr);
}

void DevsMc6809::write(uint32_t addr, uint16_t data) const {
    if (_disk->isSelected(addr)) {
        _disk->write(addr, data);
    } else if (_tick->isSelected(addr)) {
        _tick->write(addr, data);
    } else if (_acia2 && _acia2->isSelected(addr)) {
        _acia2->write(addr, data);
    } else {
        _acia->write(addr, data);
    }
}

Device *DevsMc6809::parseDevice(const char *name) const {
    if (strcasecmp(name, _acia->name()) == 0)
        return _acia;
    if (_acia2 && strcasecmp(name, _acia2->name()) == 0)
        return _acia2;
    if (strcasecmp(name, _tick->name()) == 0)
        return _tick;
    if (strcasecmp(name, _disk->name()) == 0)
        return _disk;
    if (strcasecmp(name, _mmu->name()) == 0)
        return _mmu;
    return Devs::nullDevice();
}

// The MMUs move the I/O page with them.
void DevsMc6809::enableDevice(Device *dev) {
    dev->enable(true);
    if (dev == _mmu)
        setIoBase(IO_BASE_MMU);
}

void DevsMc6809::disableDevice(Device *dev) {
    dev->enable(false);
    if (dev == _mmu)
        setIoBase(IO_BASE);
}

void DevsMc6809::printDevices() const {
    printDevice(_acia);
    if (_acia2)
        printDevice(_acia2);
    printDevice(_tick);
    printDevice(_disk);
    printDevice(_mmu);
}

}  // namespace mc6809
}  // namespace debugger

// Local Variables:
// mode: c++
// c-basic-offset: 4
// tab-width: 4
// End:
// vim: set ft=cpp et ts=4 sw=4:
