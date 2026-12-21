#ifndef __SEQ_CP1610_H__
#define __SEQ_CP1610_H__

#include "inst_cp1610.h"
#include "seq.h"

namespace debugger {
namespace cp1600 {

struct SeqCp1610 final : Seq<SeqCp1610, uint16_t, 24> {
    constexpr SeqCp1610 &mvo(uint_fast8_t rs, uint16_t to) {
        return put({InstCp1610::mvo(rs), to});
    }
    constexpr SeqCp1610 &mvii(uint16_t v, uint_fast8_t rd) {
        return put({InstCp1610::mvii(rd), v});
    }
    constexpr SeqCp1610 &gswd(uint_fast8_t rd) {
        return put(InstCp1610::gswd(rd));
    }
    constexpr SeqCp1610 &rswd(uint_fast8_t rs) {
        return put(InstCp1610::rswd(rs));
    }
    constexpr SeqCp1610 &je(uint16_t to) { return jump(to, 1); }
    constexpr SeqCp1610 &jd(uint16_t to) { return jump(to, 2); }

private:
    constexpr SeqCp1610 &jump(uint16_t to, uint_fast8_t ie) {
        return put({InstCp1610::J, InstCp1610::j2(to, ie), InstCp1610::j3(to)});
    }
};

}  // namespace cp1600
}  // namespace debugger
#endif

// Local Variables:
// mode: c++
// c-basic-offset: 4
// tab-width: 4
// End:
// vim: set ft=cpp et ts=4 sw=4:
