#include "regs_hd6120.h"
#include "debugger.h"
#include "pins_hd6120.h"
#include "seq_pdp8.h"

namespace debugger {
namespace hd6120 {

using pdp8::SeqPdp8;

namespace {
// clang-format off
//                             1         2         3         4         5         6
//                   0123456789012345678901234567890123456789012345678901234567890123456
const char line[] = "AC=XXXX MQ=XXXX L=X PC=XXXXX DF=X F=LGRPI SP1=XXXX SP2=XXXX SW=XXXX";
// clang-format on
}  // namespace

RegsHd6120::RegsHd6120(PinsHd6120 *pins) : RegsPdp8(pins), _buffer(line) {}

const char *RegsHd6120::cpu() const {
    return "6120";
}

void RegsHd6120::print() const {
    _buffer.oct12(3, _ac);
    _buffer.oct12(11, _mq);
    _buffer.hex1(18, _link());
    _buffer.oct3(23, _if());
    _buffer.oct12(24, _pc);
    _buffer.oct3(32, _df());
    _buffer.bits(36, _flags, link, "LGRPI");
    _buffer.oct12(46, _sp1);
    _buffer.oct12(55, _sp2);
    _buffer.oct12(63, _sw);
    cli.println(_buffer);
    _pins->idle();
}

void RegsHd6120::save() {
    static constexpr auto SAVE = SeqPdp8()
                                         .jms(07722)
                                         .dca(1)  // AC
                                         .acl()
                                         .dca(2)  // MQ
                                         .gcf()
                                         .dca(3)  // FLAGS
                                         .rsp1()
                                         .dca(4)  // SP1
                                         .rsp2()
                                         .dca(5);  // SP2
    uint16_t buffer[6];
    _pins->captureWrites(SAVE.data(), SAVE.size(), buffer, length(buffer));
    _pc = (buffer[0] - 1) & 07777;  // offset JMS instruction
    _ac = buffer[1];
    _mq = buffer[2];
    _flags = buffer[3];
    _sp1 = buffer[4];
    _sp2 = buffer[5];
}

void RegsHd6120::restore() {
    auto seq = SeqPdp8()
                       .cla()
                       .tad(4, _sp1)
                       .lsp1()
                       .tad(5, _sp2)
                       .lsp2()
                       .tad(2, _mq)
                       .mql()
                       .tad(3, _flags)
                       .rtf();
    // RTF turns interrupts on, one instruction late: an IOF there turns
    // them off again when the program had them off.
    if (_ieff() == 0)
        seq.iof();
    seq.tad(1, _ac).jmpI(_pc);
    _pins->injectReads(seq.data(), seq.size());
}

void RegsHd6120::breakPoint() {
    // The first JMP is the control panel vector. PEX leaves panel mode after
    // the next instruction.
    static constexpr auto EXIT_CP = SeqPdp8().jmp(07723).pg0().pex().jmp(07723);
    uint16_t buffer[1];
    _pins->captureWrites(
            EXIT_CP.data(), EXIT_CP.size(), buffer, length(buffer));
    save();
    _pc = buffer[0] - 1;  // offset break point HLT
}

void RegsHd6120::helpRegisters() const {
    cli.println("?Reg: AC PC MQ L IF DF GT IEFF SP1 SP2");
}

constexpr const char *REGS12[] = {
        "SP1",  // REG_SP1
        "SP2",  // REG_SP2
};
constexpr const char *REGS1[] = {
        "GT",  // REG_GT
};
constexpr const char *REGS3[] = {
        "IF",  // REG_IF
        "DF",  // REG_DF
};

const Regs::RegList *RegsHd6120::listRegisters(uint_fast8_t n) const {
    static constexpr RegList REG_LIST[] = {
            {REGS12, 2, REG_SP1, 07777},
            {REGS1, 1, REG_GT, 1},
            {REGS3, 2, REG_IF, 7},
    };
    if (n < 2)
        return RegsPdp8::listRegisters(n);
    return n < 5 ? &REG_LIST[n - 2] : nullptr;
}

bool RegsHd6120::setRegister(uint_fast8_t reg, uint32_t value) {
    switch (reg) {
    case REG_GT:
        set_gt(value);
        break;
    case REG_IF:
        set_if(value);
        break;
    case REG_DF:
        set_df(value);
        break;
    case REG_SP1:
        _sp1 = value;
        break;
    case REG_SP2:
        _sp2 = value;
        break;
    default:
        return RegsPdp8::setRegister(reg, value);
    }
    return false;
}

}  // namespace hd6120
}  // namespace debugger

// Local Variables:
// mode: c++
// c-basic-offset: 4
// tab-width: 4
// End:
// vim: set ft=cpp et ts=4 sw=4:
