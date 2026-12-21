#ifndef __DEBUGGER_SEQ_H__
#define __DEBUGGER_SEQ_H__

#include <stdint.h>
#include <initializer_list>

namespace debugger {

/**
 * Up to |MAX| bytes or words of instructions to inject. A target derives
 * its |SELF| with a function per instruction, each returning *this, so that
 * a sequence reads as a listing, and one without variables is a constant.
 */
template <typename SELF, typename UNIT, uint_fast8_t MAX>
struct Seq {
    constexpr const UNIT *data() const { return _buf; }
    constexpr uint_fast8_t size() const { return _len; }
    constexpr UNIT operator[](uint_fast8_t i) const { return _buf[i]; }

    constexpr SELF &put(UNIT unit) {
        _buf[_len++] = unit;
        return static_cast<SELF &>(*this);
    }
    constexpr SELF &put(std::initializer_list<UNIT> units) {
        for (auto unit : units)
            put(unit);
        return static_cast<SELF &>(*this);
    }
    constexpr SELF &be16(uint16_t v) { return put({hi(v), lo(v)}); }
    constexpr SELF &le16(uint16_t v) { return put({lo(v), hi(v)}); }
    constexpr SELF &be32(uint32_t v) { return be16(v >> 16).be16(v); }
    constexpr SELF &le32(uint32_t v) { return le16(v).le16(v >> 16); }

protected:
    static constexpr uint8_t hi(uint16_t v) { return v >> 8; }
    static constexpr uint8_t lo(uint16_t v) { return v; }

private:
    UNIT _buf[MAX] = {};
    uint_fast8_t _len = 0;
};

}  // namespace debugger
#endif

// Local Variables:
// mode: c++
// c-basic-offset: 4
// tab-width: 4
// End:
// vim: set ft=cpp et ts=4 sw=4:
