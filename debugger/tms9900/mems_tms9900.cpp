#include "mems_tms9900.h"
#include <asm_tms9900.h>
#include <dis_tms9900.h>

namespace debugger {
namespace tms9900 {

MemsTms9900::MemsTms9900(DevsTms9900 *devs)
    : DmaMemory(Endian::ENDIAN_BIG, true), _devs(devs) {
#ifdef WITH_ASSEMBLER
    _assembler = new libasm::tms9900::AsmTms9900();
#endif
#ifdef WITH_DISASSEMBLER
    _disassembler = new libasm::tms9900::DisTms9900();
#endif
}

}  // namespace tms9900
}  // namespace debugger

// Local Variables:
// mode: c++
// c-basic-offset: 4
// tab-width: 4
// End:
// vim: set ft=cpp et ts=4 sw=4:
