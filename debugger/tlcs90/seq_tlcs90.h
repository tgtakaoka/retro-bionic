#ifndef __SEQ_TLCS90_H__
#define __SEQ_TLCS90_H__

#include "seq.h"

namespace debugger {
namespace tlcs90 {

struct SeqTlcs90 final : Seq<SeqTlcs90, uint8_t, 16> {
    constexpr SeqTlcs90 &nop() { return put(0x00); }  // 0:N
    constexpr SeqTlcs90 &di() { return put(0x02); }   // 0:N
    constexpr SeqTlcs90 &ei() { return put(0x03); }   // 0:N

    // 0:2:3:N
    constexpr SeqTlcs90 &ldBc(uint16_t v) { return put(0x38).le16(v); }
    constexpr SeqTlcs90 &ldDe(uint16_t v) { return put(0x39).le16(v); }
    constexpr SeqTlcs90 &ldHl(uint16_t v) { return put(0x3A).le16(v); }
    constexpr SeqTlcs90 &ldIx(uint16_t v) { return put(0x3C).le16(v); }
    constexpr SeqTlcs90 &ldIy(uint16_t v) { return put(0x3D).le16(v); }
    constexpr SeqTlcs90 &ldSp(uint16_t v) { return put(0x3E).le16(v); }
    // 0:2:N
    constexpr SeqTlcs90 &ldA(uint8_t v) { return put({0x36, v}); }
    // LD (FFnn),v ; 0:2:d:3:F:N
    constexpr SeqTlcs90 &ldIo(uint8_t n, uint8_t v) {
        return put({0x37, n, v});
    }
    // LD A,(mn) ; 0:2:3:7:R:N
    constexpr SeqTlcs90 &ldAFrom(uint16_t mn) {
        return put(0xE3).le16(mn).put(0x2E);
    }
    // LD (mn),A ; 0:2:3:7:N:W
    constexpr SeqTlcs90 &stA(uint16_t mn) {
        return put(0xEB).le16(mn).put(0x26);
    }
    // LD (mn),SP ; 0:2:3:7:N:W:W
    constexpr SeqTlcs90 &stSp(uint16_t mn) {
        return put(0xEB).le16(mn).put(0x46);
    }

    // 0:N:d:W:W
    constexpr SeqTlcs90 &pushBc() { return put(0x50); }
    constexpr SeqTlcs90 &pushDe() { return put(0x51); }
    constexpr SeqTlcs90 &pushHl() { return put(0x52); }
    constexpr SeqTlcs90 &pushIx() { return put(0x54); }
    constexpr SeqTlcs90 &pushIy() { return put(0x55); }
    constexpr SeqTlcs90 &pushAf() { return put(0x56); }
    // 0:n:R:R:d:N ; pops |v|, after the fetch n, whose byte is dropped
    constexpr SeqTlcs90 &popAf(uint16_t v) {
        constexpr uint8_t dropped = 0x09;
        return put({0x5E, dropped}).le16(v);
    }

    constexpr SeqTlcs90 &exAf() { return put(0x09); }  // 0:N
    constexpr SeqTlcs90 &exx() { return put(0x0A); }   // 0:N

    // 0:2:3:d:J
    constexpr SeqTlcs90 &jp(uint16_t to) { return put(0x1A).le16(to); }
};

}  // namespace tlcs90
}  // namespace debugger
#endif

// Local Variables:
// mode: c++
// c-basic-offset: 4
// tab-width: 4
// End:
// vim: set ft=cpp et ts=4 sw=4:
