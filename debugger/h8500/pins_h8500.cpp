#include "pins_h8500.h"
#include "devs_h8500.h"
#include "mems_h8500.h"
#include "pins_h8500_engine.h"
#include "regs_h8500.h"

namespace debugger {
namespace h8500 {

volatile uint32_t *as_isr;
uint32_t as_mask;

void latch_as_rise() {
    constexpr auto ICR1 = 3, IMR = 5, ISR = 6, EDGE_SEL = 7;
    const auto gpio = portOutputRegister(PIN_AS);
    as_mask = digitalPinToBitMask(PIN_AS);
    gpio[IMR] &= ~as_mask;
    gpio[EDGE_SEL] &= ~as_mask;
    const auto bit = __builtin_ctz(as_mask);
    auto &icr = gpio[ICR1 + bit / 16];
    const auto shift = (bit % 16) * 2;
    icr = (icr & ~(UINT32_C(3) << shift)) | (UINT32_C(2) << shift);  // rising
    as_isr = &gpio[ISR];
}

PinsH8500::PinsH8500(const ChipH8500 &chip)
    : _chip(chip), _clock(extal_half_min_ns, chip.extalMinHz) {
    _devs = new DevsMc6800(ACIA_BASE_H8500);
    // Memory first: RegsH8500 stages its restore frame there.
    _mems = new MemsH8500(chip.addrMask);
    _regs = new RegsH8500(this, mems<MemsH8500>());
    _clockInput = clock_input_hz;
    _clockCycles = F_CPU / _clockInput;
}

bool PinsH8500::setClockInput(uint32_t hz) {
    if (hz > _chip.extalMaxHz)
        return false;
    const auto rate = _clock.setRate(hz);
    if (rate == 0)
        return false;
    _clockInput = rate;
    _clockCycles = F_CPU / rate;
    return true;
}

// DP first: the register field is in page 0, and DP is undetermined at
// reset. WCR H'F8 selects the pin wait mode with no programmed waits;
// #IRQ0's pin function is enabled where this chip has it. TP and SP give
// the CPU a stack in the park page, external, until a program sets its
// own (the reset routine Hardware Manual 4.2.3 asks for). The LDC to TP
// holds interrupts off for the next instruction, though all are masked
// from reset anyway.
bool PinsH8500::setupBus() {
    uint8_t seq[32];
    uint_fast8_t n = 0;
    const auto put = [&](std::initializer_list<uint8_t> bytes) {
        for (const auto b : bytes)
            seq[n++] = b;
    };
    put({0x04, 0x00, 0x8D});  // LDC.B   #0, DP
    if (_chip.rfshcr) {
        // MOV:G.B #0, @rfshcr:16 -- no refresh cycles, no TP state
        put({0x15, uint8_t(_chip.rfshcr >> 8), uint8_t(_chip.rfshcr), 0x06,
                0x00});
    }
    // MOV:G.B #H'F8, @wcr:16
    put({0x15, uint8_t(_chip.wcr >> 8), uint8_t(_chip.wcr), 0x06, 0xF8});
    // BSET.B  #bit, @irq0e:16
    put({0x15, uint8_t(_chip.irq0eReg >> 8), uint8_t(_chip.irq0eReg),
            uint8_t(0xC0 | _chip.irq0eBit)});
    put({0x04, uint8_t(InstH8500::STACK_PARK >> 16), 0x8F});  // LDC.B #page, TP
    // MOV:I.W #sp, R7
    put({0x5F, uint8_t(InstH8500::STACK_PARK >> 8),
            uint8_t(InstH8500::STACK_PARK)});
    put({0x20, uint8_t(-(n + 2))});  // BRA org, from the end of the BRA
    auto org = _regs->nextIp();
    execInst(seq, n, org, EXIT_ORG);
    _regs->setIp(org);
    return !_cutShort;
}

void PinsH8500::setBreakInst(uint32_t addr) const {
    _mems->put_prog(addr, InstH8500::BREAK);
}

// #IRQ0 is low-level triggered on both chips; the setup enabled its pin.
void PinsH8500::assertInt(uint8_t) {
    digitalWriteFast(PIN_IRQ0, LOW);
}

void PinsH8500::negateInt(uint8_t) {
    digitalWriteFast(PIN_IRQ0, HIGH);
}

Flow flowOf(const uint8_t *code, uint32_t addr, uint_fast8_t len,
        uint32_t &target) {
    const auto page = addr & ~UINT32_C(0xFFFF);
    const auto op = code[0];
    const auto rel8 = [&](uint_fast8_t at) {
        return page | uint16_t(addr + len + int8_t(code[at]));
    };
    const auto rel16 = [&](uint_fast8_t at) {
        return page | uint16_t(addr + len +
                               int16_t(uint16_t(code[at]) << 8 | code[at + 1]));
    };
    if ((op & 0xF0) == 0x20 || op == 0x0E) {  // Bcc d:8, BSR d:8
        target = rel8(1);
        return op == 0x21 ? FLOW_NEXT : FLOW_BRANCH;
    }
    if ((op & 0xF0) == 0x30 || op == 0x1E) {  // Bcc d:16, BSR d:16
        target = rel16(1);
        return op == 0x31 ? FLOW_NEXT : FLOW_BRANCH;
    }
    if (op == 0x10 || op == 0x18) {  // JMP, JSR @aa:16
        target = page | uint16_t(code[1]) << 8 | code[2];
        return FLOW_BRANCH;
    }
    if (op == 0x03 || op == 0x13) {  // PJSR, PJMP @aa:24
        target = uint32_t(code[1]) << 16 | uint16_t(code[2]) << 8 | code[3];
        return FLOW_BRANCH;
    }
    if ((op == 0x01 || op == 0x06 || op == 0x07) && len == 3 &&
            (code[1] & 0xF8) == 0xB8) {  // SCB Rn, d:8
        target = rel8(2);
        return FLOW_BRANCH;
    }
    switch (op) {
    case 0x08:  // TRAPA
    case 0x09:  // TRAP/VS
    case 0x0A:  // RTE
    case 0x14:  // RTD
    case 0x19:  // RTS
    case 0x1C:  // RTD
        return FLOW_POP;
    case 0x02:
        return FLOW_LDM;
    case 0x11:
        if (len < 2)
            break;
        if (code[1] == 0x14 || code[1] == 0x19 || code[1] == 0x1C)
            return FLOW_POP;  // PRTD, PRTS
        if (code[1] >= 0xC0)
            return FLOW_INDIRECT;  // PJMP, PJSR, JMP, JSR @Rn, @(d,Rn)
        break;
    }
    return FLOW_NEXT;
}

}  // namespace h8500
}  // namespace debugger

// Local Variables:
// mode: c++
// c-basic-offset: 4
// tab-width: 4
// End:
// vim: set ft=cpp et ts=4 sw=4:
