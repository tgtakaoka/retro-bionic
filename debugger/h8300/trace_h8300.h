#ifndef __TRACE_H8300_H__
#define __TRACE_H8300_H__

#include <stdint.h>

namespace debugger {
namespace h8300 {

// Finds the instructions that ran in a run of bus cycles. The bus has no
// fetch status, but instructions are aligned words fetched in sequence,
// one word ahead: a read that breaks the sequence is a branch's target, or
// data.
struct TraceH8300 {
    static constexpr uint_fast8_t MAX_CYCLES = 128;

    struct Bus {
        uint16_t addr;
        uint8_t data;
        bool read;
    };
    // An instruction that ran, and the cycle that fetched its first byte.
    struct Ran {
        uint16_t addr;
        uint8_t cycle;
    };

    void clear() { _cycles = 0; }
    void add(const Bus &bus) {
        if (_cycles < MAX_CYCLES)
            _bus[_cycles++] = bus;
    }
    // Returns how many instructions ran before the CPU stopped at |stop|;
    // 0 if the cycles don't lead there. The first may be an instruction's
    // second word, where the cycles begin inside one.
    uint_fast8_t analyze(uint16_t stop);
    const Ran &ran(uint_fast8_t i) const { return _ran[i]; }
    // Whether cycle |i| fetched an instruction's byte, run or not.
    bool fetch(uint_fast8_t i) const { return _fetch[i]; }

private:
    Bus _bus[MAX_CYCLES];
    uint_fast8_t _cycles = 0;
    bool _fetch[MAX_CYCLES];
    Ran _ran[MAX_CYCLES / 2];
    uint_fast8_t _count;

    bool wordRead(uint_fast8_t i) const;
    uint16_t word(uint_fast8_t i) const {
        return _bus[i].data << 8 | _bus[i + 1].data;
    }
    bool follow(uint_fast8_t from, uint16_t stop);
};

}  // namespace h8300
}  // namespace debugger
#endif /* __TRACE_H8300_H__ */

// Local Variables:
// mode: c++
// c-basic-offset: 4
// tab-width: 4
// End:
// vim: set ft=cpp et ts=4 sw=4:
