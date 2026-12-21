#ifndef __MEMS_TMS9900_H__
#define __MEMS_TMS9900_H__

#include "devs_tms9900.h"
#include "mems.h"

namespace debugger {
namespace tms9900 {

struct MemsTms9900 : DmaMemory {
    MemsTms9900(DevsTms9900 *devs);

    uint32_t maxAddr() const override { return UINT16_MAX; }

    // Byte-wide devices sit on the high byte of the word.
    uint16_t read(uint32_t addr) const override {
        return _devs->isSelected(addr) ? uint16(_devs->read(addr), 0)
                                       : DmaMemory::read_word(addr / 2);
    }
    void write(uint32_t addr, uint16_t data) const override {
        if (_devs->isSelected(addr)) {
            _devs->write(addr, hi(data));
        } else {
            DmaMemory::write_word(addr / 2, data);
        }
    }

    // NMI's WP and PC are the last two words
    uint16_t vec_nmi() const { return maxAddr() - 3; }

protected:
    DevsTms9900 *const _devs;
};

}  // namespace tms9900
}  // namespace debugger
#endif

// Local Variables:
// mode: c++
// c-basic-offset: 4
// tab-width: 4
// End:
// vim: set ft=cpp et ts=4 sw=4:
