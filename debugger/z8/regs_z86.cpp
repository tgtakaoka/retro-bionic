#include "regs_z86.h"
#include "char_buffer.h"
#include "debugger.h"
#include "inst_z86.h"
#include "pins_z86.h"
#include "seq_z8.h"

namespace debugger {
namespace z86 {

using z8::SeqZ8;

namespace {
// clang-format off
//                    012345678901234567890123456789012345
const char line1[] = "PC=xxxx SP=xxxx RP=xx FLAGS=CZSVDH12";
// clang-format on
}  // namespace

RegsZ86::RegsZ86(PinsZ86 *pins) : RegsZ8(pins), _buffer1(line1) {}

const char *RegsZ86::cpu() const {
    return "Z86C";
}

void RegsZ86::print() const {
    _buffer1.hex16(3, _pc);
    _buffer1.hex16(11, _sp);
    _buffer1.hex8(19, _rp);
    _buffer1.bits(28, _flags, 0x80, line1 + 28);
    cli.println(_buffer1);
    RegsZ8::print();
}

void RegsZ86::reset() {
    constexpr auto P3M = 247;
    constexpr auto P01M = 248;
    write_reg(P3M, 0x08);  // P34 = #DM
    // bit 2 selects the internal stack
    write_reg(P01M, 0x92 | ((1 - EXTERNAL_STACK) << 2));
    static constexpr auto JP_RESET = SeqZ8().jp(InstZ86::ORG_RESET);
    _pins->execInst(JP_RESET.data(), JP_RESET.size());
}

uint_fast8_t RegsZ86::save_rp() const {
    static constexpr auto SAVE_RP = SeqZ8().incw(SPH).push(RP);
    uint8_t rp;
    _pins->captureWrites(
            SAVE_RP.data(), SAVE_RP.size(), nullptr, &rp, sizeof(rp));
    return rp;
}

void RegsZ86::restore_rp(uint8_t rp) const {
    const auto RESTORE_RP = SeqZ8().srp(rp);
    _pins->execInst(RESTORE_RP.data(), RESTORE_RP.size());
}

void RegsZ86::save_sfrs() {
    _rp = save_rp();
    restore_rp(R(0));
    const auto r0 = save_r(0);
    _flags = raw_read_reg(FLAGS);
    _sp = uint16(raw_read_reg(SPH), raw_read_reg(SPL));
    restore_r(0, r0);
    restore_rp(_rp);
}

void RegsZ86::restore_sfrs() {
    restore_rp(R(0));
    write_reg(FLAGS, _flags);
    write_reg(SPH, hi(_sp));
    write_reg(SPL, lo(_sp));
    restore_rp(_rp);
}

// LDE writes to external memory, where it is captured.
uint_fast8_t RegsZ86::save_r(uint_fast8_t num) const {
    const auto SAVE_R = SeqZ8().ldeZ86(num);
    uint8_t val;
    _pins->captureWrites(
            SAVE_R.data(), SAVE_R.size(), nullptr, &val, sizeof(val));
    return val;
}

void RegsZ86::restore_r(uint_fast8_t num, uint8_t val) const {
    if (InstZ86::writeOnly(_rp, num))
        return;
    const auto LOAD_R = SeqZ8().ldR(num, val);
    _pins->execInst(LOAD_R.data(), LOAD_R.size());
}

uint_fast8_t RegsZ86::raw_read_reg(uint8_t addr) const {
    const auto READ_REG = SeqZ8().ldR0(addr).ldeZ86(0);
    uint8_t val;
    _pins->captureWrites(
            READ_REG.data(), READ_REG.size(), nullptr, &val, sizeof(val));
    return val;
}

uint_fast8_t RegsZ86::read_reg(uint_fast8_t addr) {
    const auto rp = save_rp();
    restore_rp(R(0));
    const auto r0 = save_r(0);
    uint_fast8_t val = raw_read_reg(addr);
    if (addr == RP)  // RP was moved above
        val = rp;
    restore_r(0, r0);
    restore_rp(rp);
    return val;
}

void RegsZ86::write_reg(uint8_t addr, uint8_t val) {
    const auto WRITE_REG = SeqZ8().ldImm(addr, val);
    _pins->execInst(WRITE_REG.data(), WRITE_REG.size());
    update_r(addr, val);
    if (addr == RP)  // brings other working registers into view
        save_all_r();
}

void RegsZ86::update_r(uint_fast8_t addr, uint_fast8_t val) {
    const auto rp = hi4(_rp);
    if (hi4(addr) == rp)
        _r[lo4(addr)] = val;
}

void RegsZ86::set_r(uint_fast8_t num, uint_fast8_t val) {
    write_reg(R(num), _r[num] = val);
}

void RegsZ86::set_flags(uint_fast8_t val) {
    write_reg(FLAGS, _flags = val);
}

void RegsZ86::set_sp(uint16_t val) {
    _sp = val;
    write_reg(SPH, hi(val));
    write_reg(SPL, lo(val));
}

void RegsZ86::set_rp(uint_fast8_t val) {
    write_reg(RP, _rp = val);
}

void RegsZ86::helpRegisters() const {
    cli.println("?Reg: PC SP RP FLAGS R0~R15 RR0~14");
}

}  // namespace z86
}  // namespace debugger

// Local Variables:
// mode: c++
// c-basic-offset: 4
// tab-width: 4
// End:
// vim: set ft=cpp et ts=4 sw=4:
