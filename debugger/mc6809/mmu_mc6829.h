#ifndef __MMU_MC6829_H__
#define __MMU_MC6829_H__

#include "device.h"
#include "mc6829.h"

namespace debugger {
namespace mc6809 {

/**
 * Eight MC6829s in parallel, 32 tasks over 2 MB, wired as the data
 * sheet's Figure 6: KVA from A0-A2 through a 3-to-8 decoder, RA from
 * A7-A10 so the registers sit at FE00-FE7F of task 0. PA20 is an address
 * line. Memory is deselected while the registers are; PA11-PA20 read
 * $3FF where no chip drives them, and chips driving together AND, as
 * does the data bus. I MMU puts them on the board, I -MMU takes them
 * off, and the listing shows the keys and maps.
 *
 * Every chip sees the same cycles and writes, so their S-bits, keys and
 * fuses agree, and chip 0's speak for all; each cycle's pages come from
 * a table per task, rebuilt as the chips' maps and key values change.
 */
struct MmuMc6829 final : Device {
    static constexpr uint8_t CHIPS = 8;
    static constexpr uint8_t TASKS = CHIPS * Mc6829::TASKS;
    static constexpr uint8_t PAGES = Mc6829::PAGES;
    static constexpr uint16_t PAGE_SIZE = Mc6829::PAGE_SIZE;
    static constexpr uint16_t PAGE_MASK = PAGE_SIZE - 1;
    static constexpr uint16_t REG_BASE = 0xFE00;
    static constexpr uint16_t REG_SIZE = 0x80;
    static constexpr uint8_t REG_PAGE = REG_BASE / PAGE_SIZE;
    static constexpr uint16_t VEC_SWI3 = 0xFFF2;
    static constexpr uint16_t VEC_SWI2 = 0xFFF4;
    // What the data bus reads where no chip answers.
    static constexpr uint8_t NO_RESPONSE = 0xFF;

    // Each task's pages as host memory; a slow bit sends the page's
    // accesses through the registers and devices first.
    struct Map {
        uint8_t *base[PAGES];
        uint32_t slow;
    };

    // The host memory of physical page |page|.
    typedef uint8_t *(*HostPage)(uint16_t page);

    // The devices are in physical page |ioPage| with the MMUs on, in
    // logical page |ioPageOff| without them; |host| gives the memory.
    // Off the board, logical addresses are physical $1F0000 on.
    MmuMc6829(HostPage host, uint16_t ioPage, uint8_t ioPageOff);

    const char *name() const override;
    const char *description() const override;
    void print() const override;
    void reset() override;
    bool loop() override { return false; }
    void enable(bool enabled) override;
    // MemsMc6809 selects the registers itself.
    bool isSelected(uint32_t) const override { return false; }
    uint32_t baseAddr() const override { return REG_BASE; }

    // A bus cycle's BA, BS and address, before its access: off the
    // board one load, on it BA and BS unless every cycle counts.
    void cycle(bool ba, bool bs, uint16_t addr) {
        if (_watch && ((_watch & WATCH_ALL) || ba || bs))
            event(ba, bs, addr);
    }
    const Map &map() const { return *_map; }
    // Task |t|'s map, or the board's without the MMUs.
    const Map &map(uint8_t t) const { return _enabled ? _maps[t] : _off; }
    // The vector fetch of a debugger's halt or break never happened.
    void undoVector();

    bool registerSelected(uint16_t addr) const {
        return (addr & ~(REG_SIZE - 1)) == REG_BASE &&
               registerSelected(task(), addr);
    }
    bool registerSelected(uint8_t t, uint16_t addr) const {
        return _enabled && t == Mc6829::OS_TASK &&
               (addr & ~(REG_SIZE - 1)) == REG_BASE;
    }
    uint8_t readRegister(uint16_t addr) const;
    void writeRegister(uint16_t addr, uint8_t data);
    // The physical address of logical |addr| in this cycle's task, or in
    // task |t|.
    uint32_t physical(uint16_t addr) const { return physical(task(), addr); }
    uint32_t physical(uint8_t t, uint16_t addr) const;
    // The task this cycle maps, and the page task |t| maps logical page
    // |p| to.
    uint8_t task() const { return _chips[0].task(); }
    uint16_t page(uint8_t t, uint8_t p) const { return _pa[t][p]; }

    // Board logic, not the MC6829's: SWI2 and SWI3 leave interrupts
    // unmasked, and one taken before the handler's first instruction
    // would stack through task 0 at the user's stack pointer. IRQ and
    // FIRQ are held off for HOLD_CYCLES after either's vector fetch,
    // through the handler's first instruction; |start| and |end| hold
    // and release the lines.
    static constexpr uint8_t HOLD_CYCLES = 8;
    typedef void (*Hold)(void *context);
    void setHold(Hold start, Hold end, void *context) {
        _holdStart = start;
        _holdEnd = end;
        _holdContext = context;
    }
    bool holding() const { return _hold != 0; }

private:
    // What cycle() looks at, together at the object's head: the map,
    // and whether the chips are on the board and whether each cycle
    // needs them (a running fuse, BA just high, DMA or the hold).
    const Map *_map;
    uint8_t _watch = 0;
    static constexpr uint8_t WATCH_ON = 1;
    static constexpr uint8_t WATCH_ALL = 2;
    const HostPage _host;
    const uint16_t _ioPage;
    const uint8_t _ioPageOff;
    Mc6829 _chips[CHIPS];
    uint16_t _pa[TASKS][PAGES];
    Map _maps[TASKS];
    Map _off;
    uint8_t _hold = 0;
    Hold _holdStart = nullptr;
    Hold _holdEnd = nullptr;
    void *_holdContext = nullptr;

    void event(bool ba, bool bs, uint16_t addr);
    void select() {
        _map = _enabled ? &_maps[task()] : &_off;
        _watch = !_enabled ? 0
                           : WATCH_ON | ((_chips[0].watch() || _hold) ? WATCH_ALL : 0);
    }
    void release();
    void rebuild();
    void update(uint8_t t, uint8_t p);
    // RA from A7-A10, KVA of chip |c| from A0-A2.
    static bool ra(uint16_t addr) {
        return (addr & 0x0780) == (REG_BASE & 0x0780);
    }
    static bool kva(uint16_t addr, uint8_t c) { return (addr & 7) == c; }
    void printMap(uint8_t task) const;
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
