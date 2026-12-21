#ifndef __MMU_NS32016_H__
#define __MMU_NS32016_H__

#include "mems_ns32016.h"
#include "signals_ns32016.h"

namespace debugger {
namespace ns32016 {

/**
 * Address translation with the NS32532's page tables, 4 KB pages
 * in two levels of 1024 entries. Its registers are in memory, 32 bits each:
 * PTB0, PTB1, IVAR0, IVAR1, TEAR, MCR, MSR and the read-only ID, by which a
 * program knows that the MMU is there. The tables are walked for every
 * cycle the TLB does not know.
 */
struct MmuNs32016 {
    static constexpr uint32_t base = 0xFFFC40;
    static constexpr uint32_t ID = 0x532;

    void reset() {
        for (auto &r : _regs)
            r = 0;
        flush();
    }

    /** Empty the TLB, of user pages only if |users|. */
    void flush(bool users = false) {
        for (auto &e : _tlb) {
            if (!users || (e.key & TLB_USER))
                e.key = 0;
        }
    }

    bool on() const { return _regs[MCR] & (MCR_TU | MCR_TS); }

    static bool isSelected(uint32_t addr) {
        return addr - base < (REGS + 1) * 4;
    }
    uint16_t read(uint32_t addr) const {
        const uint32_t n = (addr - base) / 4;
        const uint32_t r = (n == REGS) ? ID : _regs[n];
        return (addr & 2) ? r >> 16 : r;
    }
    void write(uint32_t addr, uint16_t data) {
        const uint32_t n = (addr - base) / 4;
        if (n == REGS)
            return;
        auto &r = _regs[n];
        r = (addr & 2) ? (r & 0xFFFF) | (uint32_t(data) << 16)
                       : (r & 0xFFFF0000) | data;
        if (n == PTB0 || n == MCR) {
            flush();
        } else if (n == PTB1) {
            flush(true);
        } else if (n == IVAR0 || n == IVAR1) {
            // Half an address drops a page too many, no harm.
            drop(r, false);
            drop(r, true);
        }
    }

    /** The physical address of |s|, or false with TEAR and MSR set. */
    bool translate(const MemsNs32016 *mems, const Signals *s, uint32_t &phys) {
        const auto modify = s->write() || s->st() == ST_RMW;
        const auto key = tlbKey(s->addr, s->user());
        auto &e = _tlb[tlbSlot(key)];
        // A first write walks, to set M.
        if (e.key == key && (e.modified || !modify)) {
            phys = e.frame | (s->addr & 0xFFF);
            return true;
        }
        const auto tex = walk(mems, s->addr, s->user(), modify, true, phys);
        if (tex == 0) {
            e = Tlb{key, phys & PG_FRAME, modify};
            return true;
        }
        _regs[TEAR] = s->addr;
        _regs[MSR] = (s->st() << 4) | (s->user() ? 8 : 0) |
                     (s->write() ? 4 : 0) | tex;
        return false;
    }

    /** Where |s| goes while the debugger has the CPU and no page may fault:
     * a trap's pushes are on the program's stack. */
    uint32_t locate(const MemsNs32016 *mems, const Signals *s) const {
        uint32_t phys;
        const auto write = s->write() && s->writeMemory();
        return walk(mems, s->addr, s->user(), write, write, phys) ? s->addr
                                                                  : phys;
    }

    /** Where a program's |addr| is, or |addr| itself if nowhere. */
    uint32_t peek(const MemsNs32016 *mems, uint32_t addr, bool user) const {
        uint32_t phys;
        return walk(mems, addr, user, false, false, phys) ? addr : phys;
    }

private:
    enum : uint8_t { PTB0, PTB1, IVAR0, IVAR1, TEAR, MCR, MSR, REGS };
    enum : uint32_t { MCR_TU = 1, MCR_TS = 2, MCR_DS = 4, MCR_AO = 8 };
    enum : uint32_t {
        PG_V = 0x001,
        PG_PROT = 0x006,
        PG_U = 0x080,
        PG_M = 0x100,
        PG_FRAME = 0xFFF000,
    };
    enum : uint8_t { TEX_PTE1 = 1, TEX_PTE2 = 2, TEX_PROT = 3 };

    uint32_t _regs[REGS] = {};

    enum : uint32_t { TLB_USER = 0x1000, TLB_VALID = 0x2000 };
    struct Tlb {
        uint32_t key;  // the page's number, TLB_USER and TLB_VALID
        uint32_t frame;
        uint32_t modified;
    };
    static constexpr uint32_t tlb_size = 64;
    Tlb _tlb[tlb_size] = {};

    static uint32_t tlbKey(uint32_t addr, bool user) {
        return ((addr >> 12) & 0xFFF) | (user ? TLB_USER | TLB_VALID : TLB_VALID);
    }
    static uint32_t tlbSlot(uint32_t key) {
        return (key ^ (key >> 6) ^ (key >> 7)) % tlb_size;
    }
    void drop(uint32_t addr, bool user) {
        const auto key = tlbKey(addr, user);
        auto &e = _tlb[tlbSlot(key)];
        if (e.key == key)
            e.key = 0;
    }

    uint8_t walk(const MemsNs32016 *mems, uint32_t addr, bool user, bool modify,
            bool mark, uint32_t &phys) const {
        const auto mcr = _regs[MCR];
        phys = addr;
        if ((mcr & (user ? MCR_TU : MCR_TS)) == 0)
            return 0;
        const auto ptb = _regs[(mcr & MCR_DS) && user ? PTB1 : PTB0];
        const uint32_t level =
                ((user && (mcr & MCR_AO) == 0) ? 4 : 0) | (modify ? 2 : 0);
        const uint32_t at1 = (ptb & PG_FRAME) | ((addr >> 22) & 3) << 2;
        const auto pte1 = mems->read32(at1);
        if ((pte1 & PG_V) == 0)
            return TEX_PTE1;
        if ((pte1 & PG_PROT) < level)
            return TEX_PROT;
        const uint32_t at2 = (pte1 & PG_FRAME) | ((addr >> 12) & 0x3FF) << 2;
        const auto pte2 = mems->read32(at2);
        if ((pte2 & PG_V) == 0)
            return TEX_PTE2;
        if ((pte2 & PG_PROT) < level)
            return TEX_PROT;
        if (mark) {
            if ((pte1 & PG_U) == 0)
                mems->write_bus(at1, pte1 | PG_U);
            const uint32_t used = pte2 | PG_U | (modify ? PG_M : 0);
            if (used != pte2)
                mems->write_bus(at2, used);
        }
        phys = (pte2 & PG_FRAME) | (addr & 0xFFF);
        return 0;
    }
};

}  // namespace ns32016
}  // namespace debugger
#endif /* __MMU_NS32016_H__ */

// Local Variables:
// mode: c++
// c-basic-offset: 4
// tab-width: 4
// End:
// vim: set ft=cpp et ts=4 sw=4:
