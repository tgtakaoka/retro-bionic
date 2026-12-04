#ifndef __REGS_TMS320C2X_H__
#define __REGS_TMS320C2X_H__

#include "char_buffer.h"
#include "regs.h"

namespace debugger {

namespace tms320c2x {

struct PinsTms320C2X;

struct RegsTms320C2X final : Regs {
    RegsTms320C2X(PinsTms320C2X *pins);

    const char *cpu() const override;
    const char *cpuName() const override { return cpu(); }
    /** Tell a C26 from a C25 by ST1 as saved right after a reset. */
    void identify();

    void print() const override;
    void reset() override {}
    /** Save where the pending fetch is the next instruction, as at reset. */
    void save() override;
    /** Save in the TRAP vector's fetch: the next instruction is TOS-1. */
    void saveTrap();
    void restore() override;

    uint32_t nextIp() const override { return _pc; }
    void helpRegisters() const override;
    const RegList *listRegisters(uint_fast8_t n) const override;
    bool setRegister(uint_fast8_t reg, uint32_t value) override;

    uint16_t read_data(uint16_t addr) const;
    void write_data(uint16_t addr, uint16_t data) const;

    // ATTENTION: bench experiments, temporary
    struct Snapshot {
        uint16_t pc, st0, st1, t;
        uint32_t acc, p;
        uint16_t ar[8];
    };
    Snapshot snapshot() const;
    void load(const Snapshot &s);
    /** Print the registers that differ from |before|; false if any did. */
    bool printDiff(const Snapshot &before) const;

private:
    PinsTms320C2X *const _pins;

    uint16_t _pc;
    uint16_t _st0;  // ARP OV OVM 1 INTM DP
    uint16_t _st1;  // ARB CNF TC SXM C 1 1 HM FSM XF FO TXM PM
    // ST1 bit 7 reads 1 on a C25; a C26's CNF1 there is 0 after a reset.
    bool _c26 = false;
    uint32_t _acc;
    uint32_t _p;
    uint16_t _t;
    uint16_t _ar[8];

    mutable CharBuffer _buffer1;
    mutable CharBuffer _buffer2;
    mutable CharBuffer _buffer3;

    uint16_t outSlot() const;
    void saveRegs();
};

}  // namespace tms320c2x
}  // namespace debugger
#endif

// Local Variables:
// mode: c++
// c-basic-offset: 4
// tab-width: 4
// End:
// vim: set ft=cpp et ts=4 sw=4:
