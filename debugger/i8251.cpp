#include "debugger.h"
#include "i8251.h"

namespace debugger {

const char *I8251::name() const {
    return _name;
}

const char *I8251::description() const {
    return "i8251";
}

void I8251::print() const {
    const auto radix = Debugger.target().inputRadix();
    const auto digits = Debugger::numDigits(8, radix);
    cli.print("  INT: Rx=");
    cli.printNum(_rxIntr, radix, digits);
    cli.print(" Tx=");
    cli.printNum(_txIntr, radix, digits);
    cli.println();
}

void I8251::resetUart() {
    _state = STATE_MODE;
    _mode = 0;
    _status = ST_TxRDY_bm | ST_TxEMPTY_bm;
    _command = 0;
    _txData = _rxData = 0;
}

void I8251::loopUart() {
    if (rxEnabled()) {
        // A line's next character waits on the USB until the last is
        // read, so the host waits instead of overrunning it.
        Stream &in = _line ? *_line : Console;
        if (in.available() > 0 && rtsEnabled() && !(_line && rxReady())) {
            _rxData = in.read();
            if (rxReady())
                _status |= ST_OE_bm;
            _status |= ST_RxRDY_bm;
            assertRxIntr();
        }
    }
    // TODO: Implement flow control
    if (txEnabled()) {
        if (_txDone) {
            _txDone = false;
            _status |= ST_TxEMPTY_bm;
            assertTxIntr();
        }
        if (txReady())
            return;
        auto sent = true;
        if (_line) {
            sent = sendLine(*_line, _txData);
        } else if (Console.availableForWrite() > 0) {
            consoleWrite(_txData);
        } else {
            sent = false;
        }
        if (sent) {
            _status |= ST_TxRDY_bm;
            _txDone = true;     // defer Tx interrupt
        }
    }
}

void I8251::write(uint32_t addr, uint16_t data) {
    if (addr == _base_addr) {
        _txData = data;
        _status &= ~(ST_TxRDY_bm | ST_TxEMPTY_bm);
        // The previous character's deferred interrupt would rise while
        // TxRDY is low, leaving no edge for when it is set again.
        _txDone = false;
        negateTxIntr();
        return;
    }

    if (addr == _base_addr + _step) {
        if (_state == STATE_COMMAND) {
            if (data & CMD_IR_bm)
                reset();
            if (data & CMD_ER_bm)
                _status &= ~(ST_FE_bm | ST_OE_bm | ST_PE_bm);
            _command = data &
                       (CMD_RTS_bm | CMD_RxEN_bm | CMD_DTR_bm | CMD_TxEN_bm);
            if (txEnabled() && (_status & ST_TxRDY_bm)) {
                assertTxIntr();
            } else {
                negateTxIntr();
            }
            if (rxEnabled() && (_status & ST_RxRDY_bm)) {
                assertRxIntr();
            } else {
                negateRxIntr();
            }
            return;
        }
        if (_state == STATE_MODE) {
            _mode = data;
            _state = ((data & MODE_STOP_gm) == MODE_SYNC_gc) ? STATE_SYNC1
                                                             : STATE_COMMAND;
            return;
        }
        if (_state == STATE_SYNC1) {
            _state = STATE_SYNC2;
            return;
        }
        // STATE_SYNC2
        _state = STATE_COMMAND;
        return;
    }
    UartBase::write(addr, data);
}

uint16_t I8251::read(uint32_t addr) {
    if (addr == _base_addr) {
        _status &= ~ST_RxRDY_bm;
        negateRxIntr();
        return _rxData;
    }
    if (addr == _base_addr + _step)
        return _status;
    return UartBase::read(addr);
}

}  // namespace debugger

// Local Variables:
// mode: c++
// c-basic-offset: 4
// tab-width: 4
// End:
// vim: set ft=cpp et ts=4 sw=4:
