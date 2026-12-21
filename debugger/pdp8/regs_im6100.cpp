#include "regs_im6100.h"
#include "debugger.h"
#include "pins_im6100.h"
#include "seq_pdp8.h"

namespace debugger {
namespace im6100 {

using pdp8::SeqPdp8;

namespace {
//                             1         2         3         4
//                   0123456789012345678901234567890123456789012
const char line[] = "AC=XXXX MQ=XXXX L=X PC=XXXX F=L_R_I SW=XXXX";
}  // namespace

RegsIm6100::RegsIm6100(PinsIm6100 *pins) : RegsPdp8(pins), _buffer(line) {}

const char *RegsIm6100::cpu() const {
    return "6100";
}

void RegsIm6100::print() const {
    _buffer.oct12(3, _ac);
    _buffer.oct12(11, _mq);
    _buffer.hex1(18, _link());
    _buffer.oct12(23, _pc);
    _buffer.bits(30, _flags, 04000, "L_R_I");
    _buffer.oct12(39, _sw);
    cli.println(_buffer);
    _pins->idle();
}

void RegsIm6100::save() {
    static constexpr auto SAVE = SeqPdp8()
                                         .jms(07722)
                                         .dummyRead()
                                         .dca(1)  // AC
                                         .dummyRead()
                                         .acl()
                                         .dca(2)  // MQ
                                         .dummyRead()
                                         .gtf()
                                         .dummyRead()
                                         .dca(3)  // FLAGS
                                         .dummyRead();
    uint16_t buffer[5];
    _pins->captureWrites(SAVE.data(), SAVE.size(), buffer, length(buffer));
    _pc = (buffer[0] - 1) & 07777;  // offset JMS instruction
    _ac = buffer[1];
    _mq = buffer[2];
    _flags = buffer[4];  // after GTF's dummy write
    // restore()'s RTF set IEFF; the program hasn't enabled interrupts yet
    if (_pins->interruptsGated())
        set_ieff(0);
}

// RTF enables interrupts after the next instruction, whatever IEFF was:
// with IEFF clear, as in a handler, the request stays gated off until the
// program enables interrupts itself.
void RegsIm6100::restore() {
    _pins->gateInterrupts(_ieff() == 0);
    auto seq =
            SeqPdp8().cla().tad(2, _mq).mql().tad(3, _flags).rtf().dummyRead();
    // RTF turns interrupts on, one instruction late: an IOF there turns
    // them off again when the program had them off.
    if (_ieff() == 0)
        seq.iof().dummyRead();
    seq.cla().tad(1, _ac).jmpI(_pc);
    _pins->injectReads(seq.data(), seq.size());
}

void RegsIm6100::breakPoint() {
    // The first JMP is the control panel vector. ION leaves panel mode after
    // the next instruction.
    static constexpr auto EXIT_CP = SeqPdp8().jmp(07723).ion().jmp(07723);
    uint16_t buffer[1];
    _pins->captureWrites(
            EXIT_CP.data(), EXIT_CP.size(), buffer, length(buffer));
    save();
    _pc = buffer[0] - 1;  // offset break point HLT
}

void RegsIm6100::helpRegisters() const {
    cli.println("?Reg: AC PC MQ LINK");
}

}  // namespace im6100
}  // namespace debugger

// Local Variables:
// mode: c++
// c-basic-offset: 4
// tab-width: 4
// End:
// vim: set ft=cpp et ts=4 sw=4:
