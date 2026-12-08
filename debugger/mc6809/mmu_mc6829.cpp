#include "mmu_mc6829.h"
#include "debugger.h"

namespace debugger {
namespace mc6809 {

MmuMc6829::MmuMc6829(HostPage host, uint16_t ioPage, uint8_t ioPageOff)
    : _host(host), _ioPage(ioPage), _ioPageOff(ioPageOff) {
    for (auto p = 0; p < PAGES; ++p)
        _off.base[p] = _host(Mc6829::RESET_PAGE - (PAGES - 1) + p);
    _off.slow = 1UL << _ioPageOff;
    reset();
}

const char *MmuMc6829::name() const {
    return "MMU";
}

const char *MmuMc6829::description() const {
    return "MC6829x8";
}

void MmuMc6829::reset() {
    for (auto &chip : _chips)
        chip.reset();
    release();
    rebuild();
}

void MmuMc6829::enable(bool enabled) {
    Device::enable(enabled);
    if (!enabled)
        release();
    select();
}

void MmuMc6829::event(bool ba, bool bs, uint16_t addr) {
    if (_hold && --_hold == 0 && _holdEnd)
        _holdEnd(_holdContext);
    for (auto &chip : _chips)
        chip.cycle(ba, bs);
    if (bs && !ba && (addr == VEC_SWI2 || addr == VEC_SWI3) && _holdStart) {
        _hold = HOLD_CYCLES;
        _holdStart(_holdContext);
    }
    select();
}

// Off the board or reset, nothing holds the lines any more.
void MmuMc6829::release() {
    if (_hold) {
        _hold = 0;
        if (_holdEnd)
            _holdEnd(_holdContext);
    }
}

void MmuMc6829::undoVector() {
    for (auto &chip : _chips)
        chip.undoVector();
    select();
}

uint8_t MmuMc6829::readRegister(uint16_t addr) const {
    uint8_t data = NO_RESPONSE;
    for (auto c = 0; c < CHIPS; ++c) {
        uint8_t val;
        if (_chips[c].read(addr, ra(addr), kva(addr, c), val))
            data &= val;
    }
    return data;
}

void MmuMc6829::writeRegister(uint16_t addr, uint8_t data) {
    auto map = false;
    auto key = false;
    for (auto c = 0; c < CHIPS; ++c) {
        const auto change = _chips[c].write(addr, ra(addr), kva(addr, c), data);
        map |= change == Mc6829::MAP_CHANGED;
        key |= change == Mc6829::KEY_CHANGED;
    }
    if (key) {
        rebuild();
    } else if (map) {
        update(_chips[0].accessKey(), (addr & (REG_SIZE - 1)) / 2);
    }
    select();  // a fuse write starts the watch
}

uint32_t MmuMc6829::physical(uint8_t t, uint16_t addr) const {
    if (!_enabled)
        return addr;
    return (uint32_t(_pa[t][addr / PAGE_SIZE]) * PAGE_SIZE) | (addr & PAGE_MASK);
}

void MmuMc6829::rebuild() {
    for (auto t = 0; t < TASKS; ++t) {
        for (auto p = 0; p < PAGES; ++p)
            update(t, p);
    }
    select();
}

void MmuMc6829::update(uint8_t t, uint8_t p) {
    uint16_t pa = Mc6829::RESET_PAGE;
    for (const auto &chip : _chips) {
        if (chip.drives(t))
            pa &= chip.page(t, p);
    }
    _pa[t][p] = pa;
    auto &map = _maps[t];
    map.base[p] = _host(pa);
    const auto bit = 1UL << p;
    const auto slow = pa == _ioPage || (t == Mc6829::OS_TASK && p == REG_PAGE);
    map.slow = slow ? (map.slow | bit) : (map.slow & ~bit);
}

// The keys, then the pages of the task in control and of the task the
// access key shows, PA20-PA11 for each 2 KB from $0000 up.
void MmuMc6829::print() const {
    const auto &chip = _chips[0];
    cli.print("  S=");
    cli.print(chip.sbit() ? '1' : '0');
    cli.print(" TASK=");
    cli.printHex(task(), 2);
    cli.print(" OPERATE=");
    cli.printHex(chip.operateKey(), 2);
    cli.print(" ACCESS=");
    cli.printHex(chip.accessKey(), 2);
    cli.print(" FUSE=");
    if (chip.fuse() < 0) {
        cli.print('-');
    } else {
        cli.printHex(chip.fuse(), 1);
    }
    cli.print(" KV=");
    for (const auto &c : _chips) {
        cli.printHex(c.keyValue(), 1);
        // Still driving $3FF out of reset.
        if (c.resetFlag())
            cli.print('*');
    }
    cli.println();
    printMap(task());
    if (chip.accessKey() != task())
        printMap(chip.accessKey());
}

void MmuMc6829::printMap(uint8_t task) const {
    constexpr auto PER_LINE = PAGES / 2;
    for (auto p = 0; p < PAGES; p += PER_LINE) {
        cli.print("  T");
        cli.printHex(task, 2);
        cli.print(':');
        cli.printHex(p * PAGE_SIZE, 4);
        for (auto i = 0; i < PER_LINE; ++i) {
            cli.print(' ');
            cli.printHex(_pa[task][p + i], 3);
        }
        cli.println();
    }
}

}  // namespace mc6809
}  // namespace debugger

// Local Variables:
// mode: c++
// c-basic-offset: 4
// tab-width: 4
// End:
// vim: set ft=cpp et ts=4 sw=4:
