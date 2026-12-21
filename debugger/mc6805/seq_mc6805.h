#ifndef __SEQ_MC6805_H__
#define __SEQ_MC6805_H__

#include "seq.h"

namespace debugger {
namespace mc6805 {

/**
 * Of the MC6805 family. The comments are the bus cycles; the MC68HC08's in
 * letters are inst_mc68hc08.h's.
 */
struct SeqMc6805 final : Seq<SeqMc6805, uint8_t, 8> {
    // 1:2 (MC6805) ; 0:2:N (MC68HC08)
    constexpr SeqMc6805 &ldaImm(uint8_t v) { return put({0xA6, v}); }
    // 1:2:3:A   (MC6805)
    // 0:2:3:A:N (MC68HC08)
    constexpr SeqMc6805 &lda(uint16_t addr) { return put(0xC6).be16(addr); }
    // 1:2:3:n:W (MC146805)
    // 1:2:3:R:W (MC68HC05)
    // 0:2:3:W:N (MC68HC08) ; ppwP
    constexpr SeqMc6805 &sta(uint16_t addr) { return put(0xC7).be16(addr); }

    // BRA *+offset
    // 1:2:n   (MC6805)
    // 0:2:n:j (MC68HC08)
    constexpr SeqMc6805 &bra(int8_t offset) {
        return put({0x20, uint8_t(offset - 2)});
    }

    // The MC68HC08's own, or used on it only
    constexpr SeqMc6805 &jmp(uint16_t to) { return put(0xCC).be16(to); }  // ppP
    constexpr SeqMc6805 &ldhx(uint16_t v) { return put(0x45).be16(v); }   // ppP
    constexpr SeqMc6805 &txs() { return put(0x94); }                      // Pp
    constexpr SeqMc6805 &pshh() { return put(0x8B); }                     // Ps
    constexpr SeqMc6805 &ais(uint8_t v) { return put({0xA7, v}); }        // pP
    constexpr SeqMc6805 &clr(uint8_t dir) { return put({0x3F, dir}); }
    constexpr SeqMc6805 &bset(uint8_t bit, uint8_t dir) {
        return put({uint8_t(0x10 | (bit << 1)), dir});
    }
    constexpr SeqMc6805 &nop() { return put(0x9D); }
};

}  // namespace mc6805
}  // namespace debugger
#endif

// Local Variables:
// mode: c++
// c-basic-offset: 4
// tab-width: 4
// End:
// vim: set ft=cpp et ts=4 sw=4:
