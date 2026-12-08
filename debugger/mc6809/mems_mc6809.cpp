#include "mems_mc6809.h"
#include <asm_mc6809.h>
#include <dis_mc6809.h>

namespace debugger {
namespace mc6809 {

MemsMc6809::MemsMc6809(DevsMc6809 *devs)
    : DmaMemory(Endian::ENDIAN_BIG), _devs(devs), _mmu(devs->mmu()) {
#ifdef WITH_ASSEMBLER
    _assembler = new libasm::mc6809::AsmMc6809();
#endif
#ifdef WITH_DISASSEMBLER
    _disassembler = new libasm::mc6809::DisMc6809();
#endif
}

Mems::Area MemsMc6809::cacheArea() const {
    return ExtMemory::extArea(DevsMc6809::EXT_PAGES * Mc6829::PAGE_SIZE,
            ExtMemory::MEM_SIZE);
}

// A slow page holds the registers or the devices, which decode the
// physical address; the rest of it is memory.
uint8_t MemsMc6809::slowRead(uint16_t addr) const {
    if (_mmu.registerSelected(addr))
        return _mmu.readRegister(addr);
    if (ioWindow(addr)) {
        const auto pa = _mmu.physical(addr);
        if (_devs->isSelected(pa))
            return _devs->read(pa);
    }
    return _mmu.map().base[addr / Mc6829::PAGE_SIZE][addr & MmuMc6829::PAGE_MASK];
}

void MemsMc6809::slowWrite(uint16_t addr, uint8_t data) const {
    if (_mmu.registerSelected(addr)) {
        _mmu.writeRegister(addr, data);
        return;
    }
    if (ioWindow(addr)) {
        const auto pa = _mmu.physical(addr);
        if (_devs->isSelected(pa)) {
            _devs->write(pa, data);
            return;
        }
    }
    _mmu.map().base[addr / Mc6829::PAGE_SIZE][addr & MmuMc6829::PAGE_MASK] = data;
}

uint16_t MemsMc6809::cycleVector(uint16_t addr) const {
    const auto &map = _mmu.map();
    const auto at = [&](uint16_t a) {
        return map.base[a / Mc6829::PAGE_SIZE][a & MmuMc6829::PAGE_MASK];
    };
    return uint16(at(addr), at(addr + 1));
}

uint16_t MemsMc6809::read(uint32_t addr) const {
    if (_mmu.registerSelected(_view, addr))
        return _mmu.readRegister(addr);
    const auto pa = _mmu.physical(_view, addr);
    if (_devs->isSelected(pa))
        return _devs->read(pa);
    return *viewAt(addr);
}

void MemsMc6809::write(uint32_t addr, uint16_t data) const {
    if (_mmu.registerSelected(_view, addr)) {
        _mmu.writeRegister(addr, data);
        return;
    }
    const auto pa = _mmu.physical(_view, addr);
    if (_devs->isSelected(pa)) {
        _devs->write(pa, data);
        return;
    }
    *viewAt(addr) = data;
}

uint16_t MemsMc6809::read_byte(uint32_t addr) const {
    return addr <= UINT16_MAX ? *viewAt(addr) : 0;
}

void MemsMc6809::write_byte(uint32_t addr, uint16_t data) const {
    if (addr <= UINT16_MAX)
        *viewAt(addr) = data;
}

}  // namespace mc6809
}  // namespace debugger

// Local Variables:
// mode: c++
// c-basic-offset: 4
// tab-width: 4
// End:
// vim: set ft=cpp et ts=4 sw=4:
