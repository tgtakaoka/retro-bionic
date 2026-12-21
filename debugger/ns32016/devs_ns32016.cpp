#include "devs_ns32016.h"
#include "debugger.h"
#include <strings.h>

namespace debugger {
namespace ns32016 {

void MmuSwitch::print() const {
    if (_enabled != _live)
        cli.println(_enabled ? "  on from the next R" : "  off from the next R");
}

void MmuSwitch::enable(bool enabled) {
    _enabled = enabled;
    // The listing prints it of an enabled device only.
    if (!enabled)
        print();
}

DevsNs32016::DevsNs32016(const Mems *mems)
    : _acia(new Mc6850()),
      _tick(new Tick()),
      _disk(new BlockDisk(mems)),
      _mmu(new MmuSwitch()) {
    _acia->setBaseAddr(ACIA_ADDR);
    _tick->setBaseAddr(TICK_ADDR);
    _disk->setBaseAddr(DISK_ADDR);
}

DevsNs32016::~DevsNs32016() {
    delete _acia;
    delete _tick;
    delete _disk;
    delete _mmu;
}

void DevsNs32016::reset() {
    _acia->reset();
    _tick->reset();
    _disk->reset();
}

void DevsNs32016::begin() {
    enableDevice(_acia);
    _tick->enable(true);
}

bool DevsNs32016::loopDevices() {
    _tick->loop();
    return _acia->loop();
}

uint16_t DevsNs32016::read(uint32_t addr) const {
    if (_disk->isSelected(addr))
        return _disk->read(addr);
    if (_tick->isSelected(addr))
        return _tick->read(addr);
    return _acia->read(addr);
}

void DevsNs32016::write(uint32_t addr, uint16_t data) const {
    if (_disk->isSelected(addr)) {
        _disk->write(addr, data);
    } else if (_tick->isSelected(addr)) {
        _tick->write(addr, data);
    } else {
        _acia->write(addr, data);
    }
}

Device *DevsNs32016::parseDevice(const char *name) const {
    if (strcasecmp(name, _acia->name()) == 0)
        return _acia;
    if (strcasecmp(name, _tick->name()) == 0)
        return _tick;
    if (strcasecmp(name, _disk->name()) == 0)
        return _disk;
    if (strcasecmp(name, _mmu->name()) == 0)
        return _mmu;
    return Devs::nullDevice();
}

void DevsNs32016::enableDevice(Device *dev) {
    if (dev == _disk || dev == _tick || dev == _mmu) {
        dev->enable(true);
        return;
    }
    _acia->enable(dev == _acia);
}

void DevsNs32016::printDevices() const {
    printDevice(_acia);
    printDevice(_tick);
    printDevice(_disk);
    printDevice(_mmu);
}

}  // namespace ns32016
}  // namespace debugger

// Local Variables:
// mode: c++
// c-basic-offset: 4
// tab-width: 4
// End:
// vim: set ft=cpp et ts=4 sw=4:
