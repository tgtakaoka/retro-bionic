#ifndef __SEQ_INS8070_H__
#define __SEQ_INS8070_H__

#include "seq.h"

namespace debugger {
namespace ins8070 {

struct SeqIns8070 final : Seq<SeqIns8070, uint8_t, 24> {
    constexpr SeqIns8070 &ldA(uint8_t v) { return put({0xC4, v}); }
    constexpr SeqIns8070 &ldEa(uint16_t v) { return put(0x84).le16(v); }
    constexpr SeqIns8070 &ldT(uint16_t v) { return put(0xA4).le16(v); }
    constexpr SeqIns8070 &ldSp(uint16_t v) { return put(0x25).le16(v); }
    constexpr SeqIns8070 &ldP2(uint16_t v) { return put(0x26).le16(v); }
    constexpr SeqIns8070 &ldP3(uint16_t v) { return put(0x27).le16(v); }
    constexpr SeqIns8070 &jmp(uint16_t to) { return put(0x24).le16(to); }

    constexpr SeqIns8070 &ldAS() { return put(0x06); }
    constexpr SeqIns8070 &ldSA() { return put(0x07); }
    constexpr SeqIns8070 &ldEaT() { return put(0x0B); }
    constexpr SeqIns8070 &ldEaSp() { return put(0x31); }
    constexpr SeqIns8070 &andS(uint8_t v) { return put({0x39, v}); }

    // At FF00 + |dir|
    constexpr SeqIns8070 &ldADir(uint8_t dir) { return put({0xC5, dir}); }
    constexpr SeqIns8070 &stADir(uint8_t dir) { return put({0xCD, dir}); }
    // ST A,-1,PC and ST EA,-1,PC: the PC is at the displacement, so these
    // store at the byte before the ST and on.
    constexpr SeqIns8070 &stAPc() { return put({0xC8, 0xFE}); }
    constexpr SeqIns8070 &stEaPc() { return put({0x88, 0xFE}); }

    constexpr SeqIns8070 &pushEa() { return put(0x08); }
    constexpr SeqIns8070 &pushP2() { return put(0x56); }
    constexpr SeqIns8070 &pushP3() { return put(0x57); }
};

}  // namespace ins8070
}  // namespace debugger
#endif

// Local Variables:
// mode: c++
// c-basic-offset: 4
// tab-width: 4
// End:
// vim: set ft=cpp et ts=4 sw=4:
