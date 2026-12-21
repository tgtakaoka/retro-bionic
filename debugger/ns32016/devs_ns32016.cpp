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
#if defined(AuxLine)
      _acia2(new Mc6850("ACIA2", AuxLine)),
#else
      _acia2(nullptr),
#endif
      _tick(new Tick()),
      _disk(new BlockDisk(mems)),
      _mmu(new MmuSwitch()) {
    _acia->setBaseAddr(ACIA_ADDR);
    if (_acia2) {
        _acia2->setBaseAddr(ACIA2_ADDR);
        // The ACIA's interrupt is 1, the tick's 2.
        _acia2->setVector(3, 3);
    }
    _tick->setBaseAddr(TICK_ADDR);
    _disk->setBaseAddr(DISK_ADDR);
}

DevsNs32016::~DevsNs32016() {
    delete _acia;
    delete _acia2;
    delete _tick;
    delete _disk;
    delete _mmu;
}

void DevsNs32016::reset() {
    _acia->reset();
    if (_acia2)
        _acia2->reset();
    _tick->reset();
    _disk->reset();
}

void DevsNs32016::begin() {
    enableDevice(_acia);
    if (_acia2)
        _acia2->enable(true);
    _tick->enable(true);
}

bool DevsNs32016::loopDevices() {
    _tick->loop();
    if (_acia2)
        _acia2->loop();
    return _acia->loop();
}

uint16_t DevsNs32016::read(uint32_t addr) const {
    if (_disk->isSelected(addr))
        return _disk->read(addr);
    if (_tick->isSelected(addr))
        return _tick->read(addr);
    if (_acia2 && _acia2->isSelected(addr))
        return _acia2->read(addr);
    return _acia->read(addr);
}

void DevsNs32016::write(uint32_t addr, uint16_t data) const {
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

Device *DevsNs32016::parseDevice(const char *name) const {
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

void DevsNs32016::enableDevice(Device *dev) {
    if (dev == _disk || dev == _tick || dev == _mmu ||
            (_acia2 && dev == _acia2)) {
        dev->enable(true);
        return;
    }
    _acia->enable(dev == _acia);
}

void DevsNs32016::printDevices() const {
    printDevice(_acia);
    if (_acia2)
        printDevice(_acia2);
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
