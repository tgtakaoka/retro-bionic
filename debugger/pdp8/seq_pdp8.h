#ifndef __SEQ_PDP8_H__
#define __SEQ_PDP8_H__

#include "seq.h"

namespace debugger {
namespace pdp8 {

/**
 * A TAD or JMP I takes the injected word that follows it, not memory. The
 * IM6100 reads once more after a JMS, a DCA and an IOT's fetch: that takes
 * a dummyRead(). An IOT writes once more too.
 */
struct SeqPdp8 final : Seq<SeqPdp8, uint16_t, 20> {
    constexpr SeqPdp8 &dummyRead() { return put(07000); }

    // TAD |addr| of page 0
    constexpr SeqPdp8 &tad(uint8_t addr, uint16_t v) {
        return put({uint16_t(01000 | addr), v});
    }
    // DCA |addr| of page 0
    constexpr SeqPdp8 &dca(uint8_t addr) { return put(03000 | addr); }
    constexpr SeqPdp8 &cla() { return put(07200); }
    constexpr SeqPdp8 &mql() { return put(07421); }  // AC->MQ
    constexpr SeqPdp8 &acl() { return put(07701); }  // MQ->AC

    // To |to| in the page the CPU is in.
    constexpr SeqPdp8 &jms(uint16_t to) { return put(04200 | (to & 0177)); }
    constexpr SeqPdp8 &jmp(uint16_t to) { return put(05200 | (to & 0177)); }
    // JMP I 0000
    constexpr SeqPdp8 &jmpI(uint16_t to) { return put({05400, to}); }

    constexpr SeqPdp8 &ion() { return put(06001); }
    constexpr SeqPdp8 &iof() { return put(06002); }
    constexpr SeqPdp8 &gtf() { return put(06004); }  // FLAGS->AC, IM6100
    constexpr SeqPdp8 &rtf() { return put(06005); }  // AC->FLAGS

    // HD6120
    constexpr SeqPdp8 &pg0() { return put(06003); }   // Reset HLTFLG
    constexpr SeqPdp8 &pex() { return put(06004); }   // Exit from Panel mode
    constexpr SeqPdp8 &gcf() { return put(06256); }   // FLAGS->AC
    constexpr SeqPdp8 &rsp1() { return put(06207); }  // SP1->AC
    constexpr SeqPdp8 &rsp2() { return put(06227); }  // SP2->AC
    constexpr SeqPdp8 &lsp1() { return put(06217); }  // AC->SP1, AC=0
    constexpr SeqPdp8 &lsp2() { return put(06237); }  // AC->SP2, AC=0
};

}  // namespace pdp8
}  // namespace debugger
#endif

// Local Variables:
// mode: c++
// c-basic-offset: 4
// tab-width: 4
// End:
// vim: set ft=cpp et ts=4 sw=4:
