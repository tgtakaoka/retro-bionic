#include "devs_pdp11.h"
#include <strings.h>
#include "debugger.h"

namespace {
#if defined(AuxLine)
constexpr uint8_t DL11B_RX = 0300;
constexpr uint8_t DL11B_TX = 0304;
#endif
}  // namespace

namespace debugger {
namespace pdp11 {

DevsPdp11::DevsPdp11(const Mems *dma)
    : _dl11(new Dl11()),
#if defined(AuxLine)
      _dl11b(dma ? new Dl11("DL11B", AuxLine, DL11B_RX, DL11B_TX) : nullptr),
#else
      _dl11b(nullptr),
#endif
      _kw11l(new Kw11l()),
      _rp(new Rp(dma)),
      _swr(new Swr()),
      _system(dma != nullptr) {
    _dl11->setBaseAddr(DL11_BASE);
    if (_dl11b)
        _dl11b->setBaseAddr(DL11B_BASE);
    _kw11l->setBaseAddr(KW11L_BASE);
    _rp->setBaseAddr(RP_BASE);
}

DevsPdp11::~DevsPdp11() {
    delete _dl11;
    delete _dl11b;
    delete _kw11l;
    delete _rp;
    delete _swr;
}

void DevsPdp11::reset() {
    _dl11->reset();
    if (_dl11b)
        _dl11b->reset();
    _kw11l->reset();
    _rp->reset();
}

void DevsPdp11::begin() {
    enableDevice(_dl11);
    if (_dl11b)
        _dl11b->enable(true);
    _kw11l->enable(_system);
    _rp->enable(_system);
    _swr->enable(_system);
}

Disk *DevsPdp11::disk() const {
    return _system ? _rp : nullptr;
}

bool DevsPdp11::loopDevices() {
    _kw11l->loop();
    _rp->loop();
    if (_dl11b)
        _dl11b->loop();
    return _dl11->loop();
}

uint16_t DevsPdp11::read(uint32_t addr) const {
    return select(addr)->read(addr);
}

uint16_t DevsPdp11::peek(uint32_t addr) const {
    return select(addr)->peek(addr);
}

void DevsPdp11::write(uint32_t addr, uint16_t data) const {
    select(addr)->write(addr, data);
}

void DevsPdp11::writeByte(uint32_t addr, uint8_t data) const {
    const auto dev = select(addr);
    if (dev == _rp) {
        _rp->writeByte(addr, data);
    } else {
        dev->write(addr, data);
    }
}

uint16_t DevsPdp11::vector() const {
    const auto vec = _dl11->acknowledge();
    return (vec == 0 && _dl11b) ? _dl11b->acknowledge() : vec;
}

uint16_t DevsPdp11::vector(uint_fast8_t level) const {
    if (level == 5 && _rp->requesting()) {
        _rp->acknowledge();
        return Rp::VECTOR;
    }
    return vector();
}

bool DevsPdp11::requesting(uint_fast8_t level) const {
    if (level == 4)
        return _dl11->vector() != 0 || (_dl11b && _dl11b->vector() != 0);
    return level == 5 && _rp->requesting();
}

Device *DevsPdp11::parseDevice(const char *name) const {
    if (strcasecmp(name, _dl11->name()) == 0)
        return _dl11;
    if (_dl11b && strcasecmp(name, _dl11b->name()) == 0)
        return _dl11b;
    if (_system && strcasecmp(name, _kw11l->name()) == 0)
        return _kw11l;
    if (_system && strcasecmp(name, _rp->name()) == 0)
        return _rp;
    if (_system && strcasecmp(name, _swr->name()) == 0)
        return _swr;
    return Devs::nullDevice();
}

// I dev turns the line clock, a disk, the switches or the second line on,
// and the console stays as it is; the DL11 is the only console.
void DevsPdp11::enableDevice(Device *dev) {
    if (dev == _kw11l || dev == _rp || dev == _swr ||
            (dev != nullptr && dev == _dl11b)) {
        dev->enable(true);
        return;
    }
    _dl11->enable(dev == _dl11);
}

void DevsPdp11::printDevices() const {
    printDevice(_dl11);
    if (_dl11b)
        printDevice(_dl11b);
    if (_system) {
        printDevice(_kw11l);
        printDevice(_rp);
        printDevice(_swr);
    }
}

}  // namespace pdp11
}  // namespace debugger

// Local Variables:
// mode: c++
// c-basic-offset: 4
// tab-width: 4
// End:
// vim: set ft=cpp et ts=4 sw=4:
