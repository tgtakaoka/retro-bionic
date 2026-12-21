#ifndef __SEQ_NS32016_H__
#define __SEQ_NS32016_H__

#include "inst_ns32016.h"
#include "seq.h"

namespace debugger {
namespace ns32016 {

/**
 * Opcode bytes (Series 32000 Instruction Manual; checked with libasm):
 * gen fields are 10101 absolute, 10100 immediate, 00rrr a register, and
 * immediates and displacements are big-endian. Save and restore take far
 * more than the rest: each sequence gives its |MAX|.
 */
template <uint_fast8_t MAX>
struct SeqNs32016 final : Seq<SeqNs32016<MAX>, uint8_t, MAX> {
    // MOVD Rn, @STORE
    constexpr SeqNs32016 &storeR(uint8_t n) {
        return this->put({b0(0x17, ABS), b1(n, ABS), STORE});
    }
    // MOVD #v, Rn
    constexpr SeqNs32016 &loadR(uint8_t n, uint32_t v) {
        return this->put({b0(0x17, n), b1(IMM, n)}).be32(v);
    }
    // MOVF Fn, @STORE
    constexpr SeqNs32016 &storeF(uint8_t n) {
        return this->put({0xBE, b0(0x05, ABS), b1(n, ABS), STORE});
    }
    // MOVF @from, Fn
    constexpr SeqNs32016 &loadF(uint8_t n, uint32_t from) {
        return this->put({0xBE, b0(0x05, n), b1(ABS, n)}).abs32(from);
    }

    // SPRi |reg|, @STORE and LPRD |reg|, #v; |reg| is an InstNs32016::REG_
    constexpr SeqNs32016 &sprd(uint8_t reg) {
        return this->put({b0(0x2F, reg << 1), b1(ABS, reg << 1), STORE});
    }
    constexpr SeqNs32016 &sprw(uint8_t reg) {
        return this->put({b0(0x2D, reg << 1), b1(ABS, reg << 1), STORE});
    }
    constexpr SeqNs32016 &lprd(uint8_t reg, uint32_t v) {
        return this->put({b0(0x6F, reg << 1), b1(IMM, reg << 1)}).be32(v);
    }
    constexpr SeqNs32016 &bispsrw(uint16_t bits) {
        return this->put({0x7D, 0xA3}).be16(bits);
    }
    constexpr SeqNs32016 &bicpsrw(uint16_t bits) {
        return this->put({0x7D, 0xA1}).be16(bits);
    }

    // SFSR @STORE
    constexpr SeqNs32016 &sfsr() {
        return this->put({0x3E, 0x77, 0x05, STORE});
    }
    // LFSR #v
    constexpr SeqNs32016 &lfsr(uint32_t v) {
        return this->put({0x3E, 0x0F, 0xA0}).be32(v);
    }
    // SETCFG [] or [F]
    constexpr SeqNs32016 &setcfg(bool f) {
        return this->put({0x0E, 0x0B, uint8_t(f ? 0x01 : 0x00)});
    }

    // Back to the sequence's origin.
    constexpr SeqNs32016 &brOrg() {
        const int d = -int(this->size());
        this->put(InstNs32016::BR);
        return d >= -64 ? this->put(d & 0x7F)
                        : this->be16(0x8000 | (d & 0x3FFF));
    }
    // JUMP @to
    constexpr SeqNs32016 &jump(uint32_t to) {
        return this->put({0x7F, 0xAA}).abs32(to);
    }
    constexpr SeqNs32016 &rett() {
        return this->put({InstNs32016::RETT, 0x00});
    }

    // An absolute address as a 4-byte displacement.
    constexpr SeqNs32016 &abs32(uint32_t addr) {
        return this->be32(0xC0000000 | (addr & 0x3FFFFFFF));
    }

private:
    static constexpr uint8_t ABS = 0x15;
    static constexpr uint8_t IMM = 0x14;
    // Where the save sequences store, by a one-byte displacement;
    // captured, never in memory.
    static constexpr uint8_t STORE = 0x20;

    // The opcode's last two bytes, |gen2| across them. SPR and LPR have a
    // 4-bit register there, one bit higher.
    static constexpr uint8_t b0(uint8_t op, uint8_t gen2) {
        return op | (gen2 & 3) << 6;
    }
    static constexpr uint8_t b1(uint8_t gen1, uint8_t gen2) {
        return gen1 << 3 | gen2 >> 2;
    }
};

}  // namespace ns32016
}  // namespace debugger
#endif

// Local Variables:
// mode: c++
// c-basic-offset: 4
// tab-width: 4
// End:
// vim: set ft=cpp et ts=4 sw=4:
