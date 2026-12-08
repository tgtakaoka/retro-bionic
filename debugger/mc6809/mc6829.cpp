#include "mc6829.h"

namespace debugger {
namespace mc6809 {

void Mc6829::reset() {
    _state.sbit = true;
    _state.fuse = -1;
    _state.afterBa = false;
    _beforeVector = _state;
    _dma = false;
    _operate = 0;
    _access = 0;
    _kv = 0;
    _resetFlag = true;
}

void Mc6829::cycle(bool ba, bool bs) {
    if (ba) {
        _state.afterBa = true;
        _dma = bs;
        return;
    }
    _dma = false;
    if (bs)
        _beforeVector = _state;
    if (_state.afterBa) {
        _state.afterBa = false;
    } else if (_state.fuse == 0) {
        _state.sbit = false;
        _state.fuse = -1;
    } else if (_state.fuse > 0) {
        --_state.fuse;
    }
    if (bs)
        _state.sbit = true;
}

void Mc6829::undoVector() {
    _state = _beforeVector;
    _dma = false;
}

// The map, S, fuse and keys answer only when the access key's task is
// this chip's; unused bits read 0; $4C-$7F never answer.
bool Mc6829::read(uint16_t addr, bool ra, bool kva, uint8_t &data) const {
    if (!selected(addr, ra))
        return false;
    const uint8_t reg = addr & 0x7F;
    if (reg >= KEY_VALUE && reg < SBIT) {
        if (!kva)
            return false;
        data = _kv;
        return true;
    }
    if (reg > OPERATE_KEY || !accessed())
        return false;
    if (reg < KEY_VALUE) {
        const auto pa = _ram[_access & 3][reg >> 1];
        data = (reg & 1) ? (pa & 0xFF) : (pa >> 8);
    } else if (reg == SBIT) {
        data = _state.sbit ? 1 : 0;
    } else if (reg == FUSE) {
        data = _state.fuse < 0 ? 0 : _state.fuse;
    } else if (reg == ACCESS_KEY) {
        data = _access;
    } else {
        data = _operate;
    }
    return true;
}

// The keys and the fuse take every write; the map RAM only when the
// access key's task is this chip's; the key value only with KVA.
Mc6829::Change Mc6829::write(uint16_t addr, bool ra, bool kva, uint8_t data) {
    if (!selected(addr, ra) || !_state.sbit)
        return NO_CHANGE;
    const uint8_t reg = addr & 0x7F;
    if (reg < KEY_VALUE) {
        if (!accessed())
            return NO_CHANGE;
        auto &pa = _ram[_access & 3][reg >> 1];
        pa = (reg & 1) ? ((pa & 0x300) | data) : (((data & 3) << 8) | (pa & 0xFF));
        return MAP_CHANGED;
    }
    if (reg < SBIT) {
        if (!kva)
            return NO_CHANGE;
        _kv = data & 7;
        _resetFlag = false;
        return KEY_CHANGED;
    }
    if (reg == FUSE) {
        _state.fuse = data & 7;
    } else if (reg == ACCESS_KEY) {
        _access = data & 0x1F;
    } else if (reg == OPERATE_KEY) {
        _operate = data & 0x1F;
    }
    return NO_CHANGE;
}

}  // namespace mc6809
}  // namespace debugger

// Local Variables:
// mode: c++
// c-basic-offset: 4
// tab-width: 4
// End:
// vim: set ft=cpp et ts=4 sw=4:
