#include "mems_h8500.h"
#include <asm_h8500.h>
#include <dis_h8500.h>

namespace debugger {
namespace h8500 {

// Both boards run in maximum mode: 24-bit addresses, CP:PC.
MemsH8500::MemsH8500(uint32_t addrMask)
    : ExtMemory(Endian::ENDIAN_BIG), _addrMask(addrMask) {
#ifdef WITH_ASSEMBLER
    _assembler = new libasm::h8500::AsmH8500();
    _assembler->setOption("maximum-mode", "on");
#endif
#ifdef WITH_DISASSEMBLER
    _disassembler = new libasm::h8500::DisH8500();
    _disassembler->setOption("maximum-mode", "on");
#endif
}

#ifdef WITH_DISASSEMBLER
namespace {
struct CodeMemory final : libasm::DisMemory {
    CodeMemory(const MemsH8500 *mems, uint32_t addr)
        : libasm::DisMemory(addr), _mems(mems) {}
    bool hasNext() const override { return address() <= _mems->maxAddr(); }
    uint8_t nextByte() override { return _mems->get_code(address()); }

private:
    const MemsH8500 *_mems;
};
}  // namespace
#endif

uint_fast8_t MemsH8500::insnLength(uint32_t addr) const {
#ifdef WITH_DISASSEMBLER
    CodeMemory mem(this, addr);
    libasm::Insn insn(addr);
    char operands[80];
    disassembler()->decode(mem, insn, operands, sizeof(operands));
    if (insn.getError() == libasm::OK)
        return insn.length();
#endif
    return 0;
}

}  // namespace h8500
}  // namespace debugger

// Local Variables:
// mode: c++
// c-basic-offset: 4
// tab-width: 4
// End:
// vim: set ft=cpp et ts=4 sw=4:
