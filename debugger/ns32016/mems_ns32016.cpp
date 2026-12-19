#include "mems_ns32016.h"
#include <asm_ns32000.h>
#include <dis_ns32000.h>

namespace debugger {
namespace ns32016 {

// libasm's NS32032 is the same instruction set; the NS32081 board turns
// its floating point instructions on.
MemsNs32016::MemsNs32016(bool fpu) : ExtMemory(Endian::ENDIAN_LITTLE) {
#ifdef WITH_ASSEMBLER
    _assembler = new libasm::ns32000::AsmNs32000();
    _assembler->setOption("fpu", fpu ? "ns32081" : "none");
#endif
#ifdef WITH_DISASSEMBLER
    _disassembler = new libasm::ns32000::DisNs32000();
    _disassembler->setOption("fpu", fpu ? "ns32081" : "none");
#endif
}

#ifdef WITH_DISASSEMBLER
namespace {
struct CodeMemory final : libasm::DisMemory {
    CodeMemory(const MemsNs32016 *mems, uint32_t addr)
        : libasm::DisMemory(addr), _mems(mems) {}
    bool hasNext() const override { return address() <= _mems->maxAddr(); }
    uint8_t nextByte() override { return _mems->get_code(address()); }

private:
    const MemsNs32016 *_mems;
};
}  // namespace
#endif

uint_fast8_t MemsNs32016::insnLength(uint32_t addr) const {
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

}  // namespace ns32016
}  // namespace debugger

// Local Variables:
// mode: c++
// c-basic-offset: 4
// tab-width: 4
// End:
// vim: set ft=cpp et ts=4 sw=4:
