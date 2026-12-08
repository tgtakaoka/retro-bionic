#ifndef __MEMS_MC6809_H__
#define __MEMS_MC6809_H__

#include "devs_mc6809.h"
#include "mems.h"

namespace debugger {
namespace mc6809 {

/**
 * Memory through the MC6829s' maps: physical $1F0000-$1FFFFF is DMAMEM's
 * first 64 KB, the logical memory of a board without the MMUs, and
 * $1E0000-$1EFFFF its second; $000000-$1DFFFF is the bottom of EXTMEM,
 * and the disk cache has the rest.
 */
struct MemsMc6809 final : DmaMemory {
    MemsMc6809(DevsMc6809 *devs);

    uint32_t maxAddr() const override { return UINT16_MAX; }
    Area cacheArea() const override;

    // The bus loop's accesses, mapped as the cycle's BA and BS say.
    uint8_t cycleRead(uint16_t addr, bool ba, bool bs) const {
        _mmu.cycle(ba, bs, addr);
        const auto &map = _mmu.map();
        const auto p = addr / Mc6829::PAGE_SIZE;
        if (map.slow & (1UL << p))
            return slowRead(addr);
        return map.base[p][addr & MmuMc6829::PAGE_MASK];
    }
    void cycleWrite(uint16_t addr, uint8_t data, bool ba, bool bs) const {
        _mmu.cycle(ba, bs, addr);
        const auto &map = _mmu.map();
        const auto p = addr / Mc6829::PAGE_SIZE;
        if (map.slow & (1UL << p)) {
            slowWrite(addr, data);
        } else {
            map.base[p][addr & MmuMc6829::PAGE_MASK] = data;
        }
    }
    // A cycle without memory, which still clocks the MMUs.
    void cycleIdle(uint16_t addr, bool ba, bool bs) const {
        _mmu.cycle(ba, bs, addr);
    }
    // The vector a bus cycle just fetched, through the map that fetched it.
    uint16_t cycleVector(uint16_t addr) const;

    // The debugger's accesses go through the map of the task the CPU
    // was in when it halted.
    uint16_t read(uint32_t addr) const override;
    void write(uint32_t addr, uint16_t data) const override;
    uint16_t read_byte(uint32_t addr) const override;
    void write_byte(uint32_t addr, uint16_t data) const override;
    // The CPU halted: its task becomes the debugger's.
    void pinView() { _view = _mmu.task(); }
    // A debugger's halt or break never fetched its vector.
    void undoVector() { _mmu.undoVector(); }

private:
    DevsMc6809 *const _devs;
    MmuMc6829 &_mmu;
    uint8_t _view = Mc6829::OS_TASK;

    // A slow page's other bytes, dummy cycles' $FFFF among them, are
    // memory without a look at the devices.
    static bool ioWindow(uint16_t addr) {
        constexpr auto OFFSET = DevsMc6809::IO_BASE & MmuMc6829::PAGE_MASK;
        static_assert(OFFSET == (DevsMc6809::IO_BASE_MMU & MmuMc6829::PAGE_MASK),
                "the I/O page sits alike in both pages");
        return ((addr & MmuMc6829::PAGE_MASK) & ~(DevsMc6809::IO_SIZE - 1)) ==
               OFFSET;
    }
    uint8_t slowRead(uint16_t addr) const;
    void slowWrite(uint16_t addr, uint8_t data) const;
    uint8_t *viewAt(uint16_t addr) const {
        return _mmu.map(_view).base[addr / Mc6829::PAGE_SIZE] +
               (addr & MmuMc6829::PAGE_MASK);
    }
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
