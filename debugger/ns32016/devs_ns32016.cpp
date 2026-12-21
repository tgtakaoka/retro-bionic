#include "devs_ns32016.h"
#include <strings.h>

namespace debugger {
namespace ns32016 {

DevsNs32016::DevsNs32016() : _acia(new Mc6850()), _tick(new Tick()) {
    _acia->setBaseAddr(ACIA_ADDR);
    _tick->setBaseAddr(TICK_ADDR);
}

DevsNs32016::~DevsNs32016() {
    delete _acia;
    delete _tick;
}

void DevsNs32016::reset() {
    _acia->reset();
    _tick->reset();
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
    if (_tick->isSelected(addr))
        return _tick->read(addr);
    return _acia->read(addr);
}

void DevsNs32016::write(uint32_t addr, uint16_t data) const {
    if (_tick->isSelected(addr)) {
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
    return Devs::nullDevice();
}

void DevsNs32016::enableDevice(Device *dev) {
    if (dev == _tick) {
        dev->enable(true);
        return;
    }
    _acia->enable(dev == _acia);
}

void DevsNs32016::printDevices() const {
    printDevice(_acia);
    printDevice(_tick);
}

}  // namespace ns32016
}  // namespace debugger

// Local Variables:
// mode: c++
// c-basic-offset: 4
// tab-width: 4
// End:
// vim: set ft=cpp et ts=4 sw=4:
