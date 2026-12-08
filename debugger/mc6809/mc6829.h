#ifndef __MC6829_H__
#define __MC6829_H__

#include <stdint.h>

namespace debugger {
namespace mc6809 {

/**
 * One MC6829 MMU: four tasks of 32 2 KB pages, and its own key value,
 * S-bit, operate key, access key and fuse, as the data sheet gives each
 * chip. The board (MmuMc6829) decodes RA and KVA, gives every chip each
 * write, and combines the chips' PA11-PA20 and data.
 */
struct Mc6829 {
    static constexpr uint8_t TASKS = 4;
    static constexpr uint8_t PAGES = 32;
    static constexpr uint16_t PAGE_SIZE = 0x800;
    static constexpr uint16_t RESET_PAGE = 0x3FF;
    // Register select RS0-RS6.
    static constexpr uint8_t KEY_VALUE = 0x40;
    static constexpr uint8_t SBIT = 0x48;
    static constexpr uint8_t FUSE = 0x49;
    static constexpr uint8_t ACCESS_KEY = 0x4A;
    static constexpr uint8_t OPERATE_KEY = 0x4B;
    static constexpr uint8_t OS_TASK = 0;
    static constexpr uint8_t DMA_TASK = 1;

    Mc6829() { reset(); }

    // RESET: map RAM keeps its contents, the rest clears, and the chip
    // drives page $3FF until its key value is written.
    void reset();

    // A bus cycle's BA and BS, before its address is mapped. BA high is
    // a DMA or halt (task 1) or SYNC's acknowledge, and stops the fuse
    // for its cycles and the one after; a vector fetch maps task 0 and
    // sets S; the cycle that finds the fuse at 0 clears S and maps the
    // operate key's task.
    void cycle(bool ba, bool bs);
    // Whether cycle() has anything to do without BA or BS.
    bool watch() const { return _state.fuse >= 0 || _state.afterBa || _dma; }
    // Forgets the last vector fetch.
    void undoVector();

    // The task this cycle maps.
    uint8_t task() const {
        return _dma ? DMA_TASK : (_state.sbit ? OS_TASK : _operate);
    }
    // Whether the chip drives PA11-PA20 for task |t|, and with what for
    // logical page |p|.
    bool drives(uint8_t t) const { return _resetFlag || _kv == (t >> 2); }
    uint16_t page(uint8_t t, uint8_t p) const {
        return _resetFlag ? RESET_PAGE : _ram[t & 3][p];
    }

    // The registers at logical |addr| with RA and KVA as given: only in
    // task 0 with A11-A15 high. read() tells whether the chip drives
    // D0-D7; write() needs S and tells what it changed.
    bool read(uint16_t addr, bool ra, bool kva, uint8_t &data) const;
    enum Change : uint8_t {
        NO_CHANGE,
        MAP_CHANGED,  // the map RAM of the access key's task
        KEY_CHANGED,  // the key value, out of reset
    };
    Change write(uint16_t addr, bool ra, bool kva, uint8_t data);

    bool sbit() const { return _state.sbit; }
    uint8_t operateKey() const { return _operate; }
    uint8_t accessKey() const { return _access; }
    // The fuse count, negative when it doesn't run.
    int8_t fuse() const { return _state.fuse; }
    uint8_t keyValue() const { return _kv; }
    bool resetFlag() const { return _resetFlag; }

private:
    struct State {
        bool sbit;
        int8_t fuse;
        bool afterBa;
    };
    State _state;
    State _beforeVector;
    bool _dma;
    uint8_t _operate;
    uint8_t _access;
    uint8_t _kv;
    bool _resetFlag;
    uint16_t _ram[TASKS][PAGES] = {};

    bool selected(uint16_t addr, bool ra) const {
        return ra && task() == OS_TASK && (addr >> 11) == 0x1F;
    }
    // Whether the access key's task is one of this chip's.
    bool accessed() const { return _kv == (_access >> 2); }
};

}  // namespace mc6809
}  // namespace debugger
#endif

// Local Variables:
// mode: c++
// c-basic-offset: 4
// tab-width: 4
// End:
// vim: set ft=cpp et ts=4 sw=4:
