#include "rp.h"
#include <string.h>
#include "debugger.h"
#include "watchdog.h"

namespace debugger {
namespace pdp11 {

namespace {
constexpr uint16_t BLOCK = 512;
constexpr DiskGeometry RP06 = {
        "RP06", Rh70::CYLINDERS, Rh70::TRACKS, Rh70::SECTORS, BLOCK, 0, 0};
}  // namespace

Rp::Rp(const Mems *mems)
    : DiskDrives(_drives, DRIVES, &RP06, 1), _mems(mems), _rh70(*this) {}

const char *Rp::name() const {
    return "RH70";
}

const char *Rp::description() const {
    return "RH70 RP06 disk";
}

void Rp::print() const {
    printDrives();
    cli.print("  CS1=");
    cli.printNum(_rh70.peek(Rh70::CS1), 8, 6);
    cli.print(" CS2=");
    cli.printNum(_rh70.peek(Rh70::CS2), 8, 6);
    cli.print(" WC=");
    cli.printNum(_rh70.peek(Rh70::WC), 8, 6);
    cli.print(" BA=");
    cli.printNum((uint32_t(_rh70.peek(Rh70::BAE)) << 16) |
                         _rh70.peek(Rh70::BA),
            8, 8);
    cli.print(" AS=");
    cli.printNum(_rh70.peek(Rh70::AS), 8, 3);
    cli.println(_request ? " requesting" : "");
}

const char *Rp::unitName(uint8_t unit) const {
    static char name[] = "hp0";
    name[2] = '0' + unit;
    return name;
}

uint8_t Rp::unitOf(const char *name) const {
    if ((name[0] | 0x20) != 'h' || (name[1] | 0x20) != 'p')
        return DRIVES;
    const auto d = name[2] - '0';
    return d >= 0 && d < DRIVES && name[3] == 0 ? d : DRIVES;
}

bool Rp::place(uint8_t, uint32_t bytes, const DiskGeometry *&format,
        uint32_t &offset) const {
    format = &RP06;
    offset = 0;
    return bytes == RP06.bytes();
}

// As a file is loaded, never in a transfer, where a missing card would
// hold the CPU for long.
void Rp::mountBeside(const char *path) {
    const auto dot = strrchr(path, '.');
    const auto slash = strrchr(path, '/');
    const size_t stem = (dot && dot > slash) ? dot - path : strlen(path);
    char name[64];
    for (auto d = 0; d < DRIVES; ++d) {
        if (stem + sizeof("1.dsk") > sizeof(name)) {
            unmountUnit(d);
            continue;
        }
        memcpy(name, path, stem);
        name[stem] = 0;
        if (d)
            strncat(name, "01" + d, 1);
        strcat(name, ".dsk");
        if (mountUnit(d, name) == MOUNT_BAD_SIZE) {
            cli.print(name);
            cli.println(": not an RP06 pack");
        }
    }
}

void Rp::unmountAll() {
    for (auto d = 0; d < DRIVES; ++d)
        unmountUnit(d);
}

void Rp::reset() {
    _rh70.reset();
    update();
}

bool Rp::loop() {
    if (!_enabled || !_rh70.service())
        return false;
    update();
    return true;
}

void Rp::enable(bool enabled) {
    if (!enabled)
        reset();
    Device::enable(enabled);
}

void Rp::update() {
    const auto request = _enabled && _rh70.requesting();
    if (request == _request)
        return;
    _request = request;
    if (request) {
        Debugger.target().assertInt(VECTOR);
    } else {
        Debugger.target().negateInt(VECTOR);
    }
}

void Rp::acknowledge() {
    _rh70.acknowledge();
    update();
}

uint16_t Rp::peek(uint32_t addr) const {
    return _rh70.peek(addr - _base_addr);
}

uint16_t Rp::read(uint32_t addr) {
    const auto data = _rh70.read(addr - _base_addr);
    update();
    return data;
}

void Rp::write(uint32_t addr, uint16_t data) {
    _rh70.write(addr - _base_addr, data);
    update();
}

void Rp::writeByte(uint32_t addr, uint8_t data) {
    _rh70.writeByte(addr - _base_addr, data);
    update();
}

bool Rp::transfer(
        uint8_t drive, uint32_t lbn, uint32_t addr, uint32_t bytes, bool toDisk) {
    auto &disk = unit(drive);
    const auto sector = DiskUnit::buffer();
    while (bytes != 0) {
        const auto n = bytes < BLOCK ? bytes : BLOCK;
        if (toDisk) {
            for (auto i = 0U; i < BLOCK; i += 2) {
                const uint16_t w = i < n ? _mems->read16(addr + i) : 0;
                sector[i] = w;
                sector[i + 1] = w >> 8;
            }
            if (!disk.write(lbn))
                return false;
        } else {
            if (!disk.read(lbn))
                return false;
            for (auto i = 0U; i < n; i += 2)
                _mems->write16(addr + i, sector[i] | (sector[i + 1] << 8));
        }
        bytes -= n;
        addr += n;
        ++lbn;
        Watchdog::feed();
    }
    return !toDisk || disk.flush();
}

}  // namespace pdp11
}  // namespace debugger

// Local Variables:
// mode: c++
// c-basic-offset: 4
// tab-width: 4
// End:
// vim: set ft=cpp et ts=4 sw=4:
