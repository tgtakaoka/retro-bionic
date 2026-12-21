#ifndef __SEQ_I8086_H__
#define __SEQ_I8086_H__

#include "inst_i8086.h"
#include "seq.h"

namespace debugger {
namespace i8086 {

struct SeqI8086 final : Seq<SeqI8086, uint8_t, 72> {
    // |reg| and |sreg| are numbered as the encodings do. A memory operand is
    // CS:[disp].
    constexpr SeqI8086 &movImm(uint8_t reg, uint16_t v) {
        return put(0xB8 | reg).le16(v);
    }
    constexpr SeqI8086 &movSregAx(uint8_t sreg) {
        return put({0x8E, uint8_t(0xC0 | (sreg << 3))});
    }
    constexpr SeqI8086 &movCsReg(uint16_t disp, uint8_t reg) {
        return cs(0x89, reg, disp);
    }
    constexpr SeqI8086 &movCsSreg(uint16_t disp, uint8_t sreg) {
        return cs(0x8C, sreg, disp);
    }
    constexpr SeqI8086 &popCs(uint16_t disp) { return cs(0x8F, 0, disp); }
    constexpr SeqI8086 &pushf() { return put(InstI8086::PUSHF); }
    constexpr SeqI8086 &aad(uint8_t base) { return put({0xD5, base}); }

    constexpr SeqI8086 &iret() { return put(InstI8086::IRET); }
    constexpr SeqI8086 &jmpf(uint16_t seg, uint16_t off) {
        return put(InstI8086::JMPF).le16(off).le16(seg);
    }
    constexpr SeqI8086 &wait() { return put(InstI8086::WAIT); }
    constexpr SeqI8086 &nops(uint8_t n) {
        while (n--)
            put(InstI8086::NOP);
        return *this;
    }

    // The 8087's
    constexpr SeqI8086 &fnstcwCs(uint16_t disp) { return cs(0xD9, 7, disp); }
    constexpr SeqI8086 &fnsaveCs(uint16_t disp) { return cs(0xDD, 6, disp); }
    constexpr SeqI8086 &frstorCs(uint16_t disp) { return cs(0xDD, 4, disp); }

private:
    // |op| on CS:[disp], |reg| its ModR/M's register or extension
    constexpr SeqI8086 &cs(uint8_t op, uint8_t reg, uint16_t disp) {
        return put({0x2E, op, uint8_t(0x06 | (reg << 3))}).le16(disp);
    }
};

}  // namespace i8086
}  // namespace debugger
#endif

// Local Variables:
// mode: c++
// c-basic-offset: 4
// tab-width: 4
// End:
// vim: set ft=cpp et ts=4 sw=4:
