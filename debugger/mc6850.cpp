#include "debugger.h"
#include "mc6850.h"

namespace debugger {

const char *Mc6850::name() const {
    return _name;
}

const char *Mc6850::description() const {
    return "MC6850";
}

void Mc6850::print() const {
    // RX and TX share the same interrupt
    const auto radix = Debugger.target().inputRadix();
    cli.print("  #IRQ: ");
    cli.printNum(_rxIntr, radix, Debugger::numDigits(8, radix));
    cli.println();
}

void Mc6850::resetUart() {
    _control = CDS_DIV1_gc;
    _status = TDRE_bm;
    _txData = _rxData = 0;
}

void Mc6850::loopUart() {
    // A line's next character waits on the USB until the last is read,
    // so the host waits instead of overrunning it.
    Stream &in = _line ? *_line : Console;
    if (in.available() > 0 && !(_line && rxReady())) {
        _rxData = in.read();
        if (rxReady())
            _status |= OVRN_bm;
        _status |= RDRF_bm;
        if (rxIntEnabled())
            assertRxIntr();
    }
    // TODO: Implement flow control
    if (_txDone) {
        _txDone = false;
        _status |= TDRE_bm;
        if (txIntEnabled())
            assertTxIntr();
    }
    Stream &out = _line ? *_line : Console;
    if (out.availableForWrite() > 0 && !txReady()) {
        if (_line) {
            _line->write(_txData);
        } else {
            consoleWrite(_txData);
        }
        _txDone = true;     // defer Tx interrupt
    }
}

void Mc6850::assertIntreq(uint8_t name) {
    _status |= IRQF_bm;
    UartBase::assertIntreq(name);
}

void Mc6850::negateIntreq(uint8_t name) {
    UartBase::negateIntreq(name);
    _status &= ~IRQF_bm;
}

void Mc6850::write(uint32_t addr, uint16_t data) {
    if (addr == _base_addr) {
        _control = data;
        if (masterReset()) {
            negateRxIntr();
            negateTxIntr();
            _status = TDRE_bm;
        }
        // TODO: flow control
        if (txReady() && txIntEnabled()) {
            assertTxIntr();
        } else {
            negateTxIntr();
        }
        if (rxReady() && rxIntEnabled()) {
            assertRxIntr();
        } else {
            negateRxIntr();
        }
    } else if (addr == _base_addr + _step) {
        _txData = data;
        _status &= ~TDRE_bm;
        negateTxIntr();
    } else {
        // RX and TX share the same interrupt
        _rxIntr = _txIntr = data;
    }
}

uint16_t Mc6850::read(uint32_t addr) {
    if (addr == _base_addr)
        return _status;
    if (addr == _base_addr + _step) {
        _status &= ~(RDRF_bm | OVRN_bm);
        negateRxIntr();
        return _rxData;
    }
    // RX and TX share the same interrupt
    return _rxIntr;
}

uint16_t Mc6850::peek(uint32_t addr) const {
    if (addr == _base_addr)
        return _status;
    if (addr == _base_addr + _step)
        return _rxData;
    return _rxIntr;
}

}  // namespace debugger

// Local Variables:
// mode: c++
// c-basic-offset: 4
// tab-width: 4
// End:
// vim: set ft=cpp et ts=4 sw=4:
