#include "uart_base.h"

#include "debugger.h"

namespace debugger {

// The base address and the interrupt vectors are board wiring, which a
// reset leaves alone.
void UartBase::reset() {
    negateRxIntr();
    negateTxIntr();
    _rxVec = _txVec = 0;
    _txDone = false;
    resetUart();
}

void UartBase::setVector(uint8_t rx, uint8_t tx) {
    negateRxIntr();
    negateTxIntr();
    _rxIntr = rx;
    _txIntr = tx;
}

bool UartBase::loop() {
    if (!_enabled)
        return false;
    loopUart();
    return true;
}

// What nobody reads fills the port, and a program waiting for its output
// to drain would wait forever.
bool UartBase::sendLine(Stream &line, uint8_t data) {
#if defined(AuxLine)
    if (&line == &AuxLine && !AuxLine.dtr())
        return true;
#endif
    if (line.availableForWrite() <= 0)
        return false;
    line.write(data);
    return true;
}

void UartBase::assertRxIntr() {
    if (_rxIntr == 0)
        return;
    _rxVec = _rxIntr;
    assertIntreq(_rxIntr);
}

void UartBase::assertTxIntr() {
    if (_txIntr == 0)
        return;
    _txVec = _txIntr;
    assertIntreq(_txIntr);
}

void UartBase::negateRxIntr() {
    if (_rxIntr == 0 || _rxVec == 0)
        return;
    _rxVec = 0;
    // keep a line Tx shares while Tx still asserts it
    if (_rxIntr != _txVec)
        negateIntreq(_rxIntr);
}

void UartBase::negateTxIntr() {
    if (_txIntr == 0 || _txVec == 0)
        return;
    _txVec = 0;
    // keep a line Rx shares while Rx still asserts it
    if (_txIntr != _rxVec)
        negateIntreq(_txIntr);
}

void UartBase::assertIntreq(uint8_t name) {
    Debugger.target().assertInt(name);
}

void UartBase::negateIntreq(uint8_t name) {
    Debugger.target().negateInt(name);
}

// A request pending on the old vector moves to the new one; left asserted,
// a vector of 0 could never negate it.
void UartBase::write(uint32_t addr, uint16_t data) {
    if (addr == _base_addr + 2 * _step) {
        const auto pending = _rxVec != 0;
        negateRxIntr();
        _rxIntr = data;
        if (pending)
            assertRxIntr();
    } else if (addr == _base_addr + 3 * _step) {
        const auto pending = _txVec != 0;
        negateTxIntr();
        _txIntr = data;
        if (pending)
            assertTxIntr();
    }
}

uint16_t UartBase::read(uint32_t addr) {
    if (addr == _base_addr + 2 * _step) {
        return _rxIntr;
    } else if (addr == _base_addr + 3 * _step) {
        return _txIntr;
    }
    return 0;
}

}  // namespace debugger

// Local Variables:
// mode: c++
// c-basic-offset: 4
// tab-width: 4
// End:
// vim: set ft=cpp et ts=4 sw=4:
