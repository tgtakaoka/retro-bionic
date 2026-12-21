#ifndef __SEQ_CDP1802_H__
#define __SEQ_CDP1802_H__

#include "inst_cdp1802.h"
#include "seq.h"

namespace debugger {
namespace cdp1802 {

struct SeqCdp1802 final : Seq<SeqCdp1802, uint8_t, 8> {
    constexpr SeqCdp1802 &sav() { return put(0x78); }  // M(R(X))=T
    constexpr SeqCdp1802 &str(uint8_t n) { return put(0x50 | n); }
    constexpr SeqCdp1802 &mark() { return put(0x79); }  // T=X,P
    constexpr SeqCdp1802 &sep(uint8_t n) { return put(InstCdp1802::SEP | n); }
    constexpr SeqCdp1802 &sex(uint8_t n) { return put(InstCdp1802::SEX | n); }

    constexpr SeqCdp1802 &req() { return put(InstCdp1802::REQ); }
    constexpr SeqCdp1802 &seq() { return put(InstCdp1802::SEQ); }
    constexpr SeqCdp1802 &shrc() { return put(0x76); }  // DF=D bit 0

    constexpr SeqCdp1802 &ldi(uint8_t v) { return put({InstCdp1802::LDI, v}); }
    constexpr SeqCdp1802 &phi(uint8_t n) { return put(InstCdp1802::PHI | n); }
    constexpr SeqCdp1802 &plo(uint8_t n) { return put(InstCdp1802::PLO | n); }

    // RET sets IE and DIS clears it. The X,P that follows is read from
    // M(R(X)).
    constexpr SeqCdp1802 &ret(uint8_t xp) {
        return put({InstCdp1802::RET, xp});
    }
    constexpr SeqCdp1802 &dis(uint8_t xp) {
        return put({InstCdp1802::DIS, xp});
    }
};

}  // namespace cdp1802
}  // namespace debugger
#endif

// Local Variables:
// mode: c++
// c-basic-offset: 4
// tab-width: 4
// End:
// vim: set ft=cpp et ts=4 sw=4:
