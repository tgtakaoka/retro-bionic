#include "trace_h8300.h"
#include <string.h>
#include "inst_h8300.h"

namespace debugger {
namespace h8300 {

namespace {
// Where an instruction sends the CPU.
enum Flow : uint8_t {
    NEXT,
    BRANCH,       // Bcc: fetches its target, then goes on there or not
    JUMP,         // BRA, BSR, JMP/JSR @aa:16: its target
    RETURN,       // RTS: the word it pops
    RETURN_INT,   // RTE: the second word it pops
    JUMP_VECTOR,  // JMP/JSR @@aa:8: the word it reads
    JUMP_REG,     // JMP/JSR @Rn
};

Flow flowOf(uint8_t op) {
    if (op == 0x40 || op == 0x55 || op == 0x5A || op == 0x5E)
        return JUMP;
    if ((op & 0xF0) == 0x40)
        return BRANCH;
    switch (op) {
    case 0x54:
        return RETURN;
    case 0x56:
        return RETURN_INT;
    case 0x5B:
    case 0x5F:
        return JUMP_VECTOR;
    case 0x59:
    case 0x5D:
        return JUMP_REG;
    default:
        return NEXT;
    }
}

// Instructions are one word or two, by their first byte.
bool twoWords(uint8_t op) {
    switch (op) {
    case 0x5A:  // JMP @aa:16
    case 0x5E:  // JSR @aa:16
    case 0x6A:  // MOV.B @aa:16
    case 0x6B:  // MOV.W @aa:16
    case 0x6E:  // MOV.B @(d:16,Rn)
    case 0x6F:  // MOV.W @(d:16,Rn)
    case 0x79:  // MOV.W #xx:16
        return true;
    default:
        return (op & 0xFC) == 0x7C || op == 0x7B;  // bit in memory, EEPMOV
    }
}

constexpr uint8_t EEPMOV = 0x7B;
// More data bytes than an instruction and an interrupt read between two
// fetches: the trace is lost.
constexpr uint_fast8_t MAX_DATA = 8;
}  // namespace

bool TraceH8300::wordRead(uint_fast8_t i) const {
    if (i + 1 >= _cycles)
        return false;
    const auto &high = _bus[i], &low = _bus[i + 1];
    return high.read && low.read && (high.addr & 1) == 0 &&
           low.addr == high.addr + 1;
}

uint_fast8_t TraceH8300::analyze(uint16_t stop) {
    for (uint_fast8_t i = 0; i < _cycles; ++i) {
        if (wordRead(i) && follow(i, stop))
            return _count;
    }
    memset(_fetch, 0, sizeof(_fetch));
    return _count = 0;
}

bool TraceH8300::follow(uint_fast8_t from, uint16_t stop) {
    memset(_fetch, 0, sizeof(_fetch));
    _count = 0;
    uint16_t fetched = _bus[from].addr;  // the next word in sequence
    uint16_t next = fetched;             // the next instruction
    uint_fast8_t run = 0;                // the sequence's first in |_ran|
    // Since the last fetch.
    uint_fast8_t data = 0;   // data bytes read
    uint_fast8_t words = 0;  // data words read
    uint16_t value = 0;      // the last of them
    // An interrupt's handler, and the PC pushed for it.
    bool vectored = false;
    uint16_t handler = 0, pushed = 0;
    uint8_t writes[4] = {};
    bool eepmov = false;

    const auto begin = [&](uint16_t addr) {
        fetched = next = addr;
        run = _count;
    };
    // The instruction that may leave the sequence here, _count if none: a
    // one-word branch once the word past it is fetched, a two-word jump at its
    // own end, both 4 bytes from their start.
    const auto leaver = [&] {
        for (auto k = _count; k > run && k + 2 > _count; --k) {
            if (_ran[k - 1].addr == uint16_t(fetched - 4))
                return uint_fast8_t(k - 1);
        }
        return _count;
    };
    // Whether it goes to |addr|.
    const auto leavesTo = [&](uint_fast8_t k, uint16_t addr) {
        const auto i = _ran[k].cycle;
        switch (flowOf(_bus[i].data)) {
        case BRANCH:
        case JUMP:
            if (twoWords(_bus[i].data)) {
                uint16_t to = 0;
                for (uint_fast8_t j = i + 2; j < _cycles; ++j) {
                    if (_fetch[j] &&
                            _bus[j].addr == uint16_t(_ran[k].addr + 2)) {
                        to = word(j);
                        break;
                    }
                }
                return addr == to;
            }
            return addr ==
                   uint16_t(_ran[k].addr + 2 + int8_t(_bus[i + 1].data));
        case RETURN:
        case JUMP_VECTOR:
            return words >= 1 && addr == value;
        case RETURN_INT:
            return words >= 2 && addr == value;
        case JUMP_REG:
            return addr != fetched;
        default:
            return false;
        }
    };

    // Whether a Bcc whose target cycle |i| fetched went there: the next
    // fetch tells, or where the CPU stopped.
    const auto taken = [&](uint_fast8_t i) {
        for (uint_fast8_t j = i + 2; j < _cycles; ++j) {
            if (!wordRead(j))
                continue;
            if (_bus[j].addr == fetched)
                return false;
            if (_bus[j].addr == uint16_t(_bus[i].addr + 2))
                return true;
        }
        return stop == _bus[i].addr;
    };

    for (auto i = from; i < _cycles; ++i) {
        const auto &bus = _bus[i];
        if (!bus.read) {
            memmove(writes, writes + 1, sizeof(writes) - 1);
            writes[sizeof(writes) - 1] = bus.data;
            continue;
        }
        const auto isWord = wordRead(i);
        const auto k = leaver();
        if (isWord && vectored && bus.addr == handler) {
            while (_count > run && _ran[_count - 1].addr >= pushed)
                --_count;
            begin(handler);
        } else if (isWord && k != _count && leavesTo(k, bus.addr)) {
            if (flowOf(_bus[_ran[k].cycle].data) == BRANCH && !taken(i)) {
                _fetch[i] = _fetch[i + 1] = true;
                ++i;
                continue;
            }
            // What was fetched past the branch didn't run.
            _count = k + 1;
            begin(bus.addr);
        } else if (bus.addr != fetched) {
            data += isWord ? 2 : 1;
            if (data > MAX_DATA && !eepmov)
                return false;
            if (!isWord)
                continue;
            value = word(i++);
            ++words;
            if (bus.addr < InstH8300::VEC_END) {
                vectored = true;
                handler = value;
                pushed = writes[0] << 8 | writes[1];
            }
            continue;
        } else if (!isWord) {
            break;  // the stop cut the fetch
        } else if (k != _count) {
            const auto flow = flowOf(_bus[_ran[k].cycle].data);
            if (flow != NEXT && flow != BRANCH)
                return false;  // went on past a jump
        }

        // A word of the sequence.
        _fetch[i] = _fetch[i + 1] = true;
        data = words = 0;
        vectored = false;
        if (fetched == next) {
            _ran[_count++] = Ran{fetched, uint8_t(i)};
            next += twoWords(bus.data) ? 4 : 2;
            eepmov = eepmov || bus.data == EEPMOV;
        }
        fetched += 2;
        ++i;
    }

    // The CPU stopped between instructions, its prefetch past them: at
    // one fetched, after the last, or at a branch's target.
    for (auto k = run; k < _count; ++k) {
        if (_ran[k].addr == stop) {
            _count = k;
            return true;
        }
    }
    if (next == stop)
        return true;
    const auto k = leaver();
    if (k != _count && leavesTo(k, stop)) {
        _count = k + 1;
        return true;
    }
    return false;
}

}  // namespace h8300
}  // namespace debugger

// Local Variables:
// mode: c++
// c-basic-offset: 4
// tab-width: 4
// End:
// vim: set ft=cpp et ts=4 sw=4:
