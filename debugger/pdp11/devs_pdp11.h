#ifndef __DEVS_PDP11_H__
#define __DEVS_PDP11_H__

#include "devs.h"
#include "dl11.h"
#include "kw11l.h"
#include "rp.h"
#include "swr.h"

// The console's address.
#define DL11_BASE 0177560
// The second line's, 2.11BSD's tty01 (dtab `cn 1 176500 300`).
#define DL11B_BASE 0176500
// The line clock's address.
#define KW11L_BASE 0177546
// The disk controller's address.
#define RP_BASE 0176700

namespace debugger {
namespace pdp11 {

struct DevsPdp11 final : Devs {
    // With |dma|, the memory a disk transfers with, the board has the
    // line clock and the disks.
    DevsPdp11(const Mems *dma = nullptr);
    ~DevsPdp11();

    void begin() override;
    void reset() override;
    bool loopDevices() override;
    // A byte's address selects its word.
    bool isSelected(uint32_t addr) const override {
        return _dl11->isSelected(addr & ~1) ||
               (_dl11b && _dl11b->isSelected(addr & ~1)) ||
               _kw11l->isSelected(addr & ~1) || _rp->isSelected(addr & ~1) ||
               _swr->isSelected(addr & ~1);
    }
    uint16_t read(uint32_t addr) const override;
    // What read() would return, without its side effects.
    uint16_t peek(uint32_t addr) const;
    void write(uint32_t addr, uint16_t data) const override;
    // A byte write: a high byte keeps its odd address, except on the
    // RH70, whose registers take each byte their own way.
    void writeByte(uint32_t addr, uint8_t data) const;
    // The vector an interrupt acknowledge reads; it drops that request.
    uint16_t vector() const override;
    // The same for a CPU that tells the level it acknowledges: 5 is the
    // disk's, 4 the lines'.
    uint16_t vector(uint_fast8_t level) const;
    // Whether a device requests an interrupt at |level|.
    bool requesting(uint_fast8_t level) const;
    // The CPU took the line clock's interrupt.
    void acknowledgeClock() const { _kw11l->acknowledge(); }

    Device *parseDevice(const char *name) const override;
    void enableDevice(Device *dev) override;
    void printDevices() const override;
    Disk *disk() const override;

private:
    Dl11 *_dl11;
    Dl11 *_dl11b;  // nullptr without the line clock and disks or AuxLine
    Kw11l *_kw11l;
    Rp *_rp;
    Swr *_swr;
    const bool _system;

    Device *select(uint32_t addr) const {
        if (_dl11b && _dl11b->isSelected(addr & ~1))
            return _dl11b;
        if (_kw11l->isSelected(addr & ~1))
            return _kw11l;
        if (_rp->isSelected(addr & ~1))
            return _rp;
        if (_swr->isSelected(addr & ~1))
            return _swr;
        return _dl11;
    }
};

}  // namespace pdp11
}  // namespace debugger
#endif /* __DEVS_PDP11_H__ */

// Local Variables:
// mode: c++
// c-basic-offset: 4
// tab-width: 4
// End:
// vim: set ft=cpp et ts=4 sw=4:
