#ifndef __TRACK_MC68HC08_H__
#define __TRACK_MC68HC08_H__

#include <stdint.h>

#include "inst_mc68hc08.h"

namespace debugger {
namespace mc68hc08 {

/**
 * Follows the bus cycles of a run through each instruction's letters
 * (inst_mc68hc08.h), to find the cycle that fetches the next opcode: the
 * MC68HC08AZ0 has no pin that tells.
 *
 * An interrupt makes SWI's cycles in place of an instruction and shows as
 * pushes where the instruction reads. Its first cycle repeats the opcode
 * fetch, which a 1-byte instruction takes as its own; woken from WAIT or
 * STOP it may push at once. The pushes in a row so far place it.
 */
struct TrackMc68HC08 {
    // A run starts at opcode |opc|, just fetched.
    void begin(uint8_t opc) {
        _pushes = 0;
        start(opc);
    }
    // Picks up at cycle |at| of |cycles|.
    void resync(const char *cycles, uint_fast8_t at) {
        _cycles = cycles;
        _at = at;
    }
    // The letter of the cycle in progress; 0 for an undefined opcode.
    char expect() const { return _cycles[_at]; }
    bool unknown() const { return *_cycles == 0; }
    // Whether the cycle in progress is an instruction's first.
    bool atStart() const { return _at == 0; }

    enum Cycle : uint8_t {
        LOST,   // fits neither the instruction nor an interrupt
        CYCLE,  // any other
        FETCH,  // fetched the next opcode
    };
    // Takes the cycle just made.
    Cycle track(bool write, uint8_t data) {
        auto c = _cycles[_at];
        if (c == 0 || write != (c == 'w' || c == 's')) {
            if (!write || _pushes >= 5)
                return LOST;
            _cycles = InstMc68HC08::INTERRUPT;
            _at = _pushes + 1;
            c = 's';
        }
        _pushes = write ? _pushes + 1 : 0;
        if (_cycles == PREFIX_CYCLES) {
            const auto cycles = InstMc68HC08::cycles9E(data);
            _cycles = cycles ? cycles : NO_CYCLES;
            if (cycles == nullptr)
                return LOST;
        }
        if (c == 'P')
            _next = data;
        if (_cycles[++_at] == 0)
            start(_next);
        return c == 'P' ? FETCH : CYCLE;
    }

private:
    // A 9E opcode's first cycle fetches its second byte.
    static constexpr const char *PREFIX_CYCLES = "p";
    // An undefined opcode.
    static constexpr const char *NO_CYCLES = "";

    const char *_cycles = NO_CYCLES;
    uint_fast8_t _at = 0;
    uint8_t _next = 0;
    uint_fast8_t _pushes = 0;

    void start(uint8_t opc) {
        if (opc == InstMc68HC08::PREFIX) {
            _cycles = PREFIX_CYCLES;
        } else {
            const auto cycles = InstMc68HC08::cycles(opc);
            _cycles = cycles ? cycles : NO_CYCLES;
        }
        _at = 0;
    }
};

}  // namespace mc68hc08
}  // namespace debugger
#endif

// Local Variables:
// mode: c++
// c-basic-offset: 4
// tab-width: 4
// End:
// vim: set ft=cpp et ts=4 sw=4:
