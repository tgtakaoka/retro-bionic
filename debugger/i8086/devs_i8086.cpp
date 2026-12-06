#include "devs_i8086.h"
#include <strings.h>
#include "debugger.h"
#include "i8251.h"
#include "pc_disk.h"
#include "timer.h"

namespace debugger {
namespace i8086 {

DevsI8086::DevsI8086(const Mems *mems)
    : DevsI8080(new PcDisk(mems)),
      _timer(new Timer()),
#if defined(AuxLine)
      _usart2(new I8251("USART2", AuxLine)) {
    _usart2->setBaseAddr(USART2_BASE);
#else
      _usart2(nullptr) {
#endif
    _timer->setBaseAddr(TIMER_BASE);
}

DevsI8086::~DevsI8086() {
    delete _timer;
    delete _usart2;
}

void DevsI8086::begin() {
    DevsI8080::begin();
    _timer->enable(true);
    if (_usart2)
        _usart2->enable(true);
}

void DevsI8086::reset() {
    _timer->reset();
    if (_usart2)
        _usart2->reset();
    DevsI8080::reset();
}

bool DevsI8086::loopDevices() {
    _timer->loop();
    if (_usart2)
        _usart2->loop();
    return DevsI8080::loopDevices();
}

bool DevsI8086::isSelected(uint32_t addr) const {
    return _timer->isSelected(addr) ||
           (_usart2 && _usart2->isSelected(addr)) ||
           DevsI8080::isSelected(addr);
}

uint16_t DevsI8086::read(uint32_t addr) const {
    if (_timer->isSelected(addr))
        return _timer->read(addr);
    if (_usart2 && _usart2->isSelected(addr))
        return _usart2->read(addr);
    return DevsI8080::read(addr);
}

void DevsI8086::write(uint32_t addr, uint16_t data) const {
    if (_timer->isSelected(addr)) {
        _timer->write(addr, data);
    } else if (_usart2 && _usart2->isSelected(addr)) {
        _usart2->write(addr, data);
    } else {
        DevsI8080::write(addr, data);
    }
}

// The tick comes before the console, as IRQ0 does, and the console
// before the second line.
uint16_t DevsI8086::vector() const {
    auto type = _timer->vector();
    if (type == 0)
        type = DevsI8080::vector();
    if (type == 0 && _usart2)
        type = _usart2->vector();
    return type;
}

Device *DevsI8086::parseDevice(const char *name) const {
    if (strcasecmp(name, _timer->name()) == 0)
        return _timer;
    if (_usart2 && strcasecmp(name, _usart2->name()) == 0)
        return _usart2;
    return DevsI8080::parseDevice(name);
}

// I TIMER and I USART2 turn them on; the others as the 8080 has them.
void DevsI8086::enableDevice(Device *dev) {
    if (dev == _timer || (_usart2 && dev == _usart2)) {
        dev->enable(true);
        return;
    }
    DevsI8080::enableDevice(dev);
}

void DevsI8086::printDevices() const {
    DevsI8080::printDevices();
    if (_usart2)
        printDevice(_usart2);
    printDevice(_timer);
}

}  // namespace i8086
}  // namespace debugger

// Local Variables:
// mode: c++
// c-basic-offset: 4
// tab-width: 4
// End:
// vim: set ft=cpp et ts=4 sw=4:
