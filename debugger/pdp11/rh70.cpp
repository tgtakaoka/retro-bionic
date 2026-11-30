#include "rh70.h"

namespace debugger {
namespace pdp11 {

namespace {
// CS1
constexpr uint16_t CS1_GO = 0000001;
constexpr uint16_t CS1_FN = 0000076;
constexpr uint16_t CS1_IE = 0000100;
constexpr uint16_t CS1_DONE = 0000200;
constexpr uint16_t CS1_A17_16 = 0001400;
constexpr uint16_t CS1_DVA = 0004000;  // drive available
constexpr uint16_t CS1_TRE = 0040000;  // transfer error
constexpr uint16_t CS1_SC = 0100000;   // special condition
// CS2
constexpr uint16_t CS2_UNIT = 0000007;
constexpr uint16_t CS2_BAI = 0000010;  // inhibit BA's increment
constexpr uint16_t CS2_CLR = 0000040;  // controller clear
constexpr uint16_t CS2_IR = 0000100;   // input ready
constexpr uint16_t CS2_OR = 0000200;   // output ready
constexpr uint16_t CS2_PGE = 0002000;  // program error
constexpr uint16_t CS2_NEM = 0004000;  // non-existent memory
constexpr uint16_t CS2_NED = 0010000;  // non-existent drive
constexpr uint16_t CS2_RW = 0000037;
constexpr uint16_t CS2_ERR = 0177400;
// DS
constexpr uint16_t DS_VV = 0000100;   // volume valid
constexpr uint16_t DS_DRY = 0000200;  // drive ready
constexpr uint16_t DS_DPR = 0000400;  // drive present
constexpr uint16_t DS_MOL = 0010000;  // medium online
constexpr uint16_t DS_ERR = 0040000;
constexpr uint16_t DS_ATA = 0100000;
// ER1
constexpr uint16_t ER1_ILF = 0000001;  // illegal function
constexpr uint16_t ER1_AOE = 0001000;  // address overflow: past the pack
constexpr uint16_t ER1_IAE = 0002000;  // invalid address
constexpr uint16_t ER1_UNS = 0040000;  // drive unsafe: no pack, the card failed
// DT
constexpr uint16_t DT_RP06 = 0020022;  // moving head, RP06
// The functions, GO included.
constexpr uint16_t FN_NOP = 001;
constexpr uint16_t FN_SEEK = 005;
constexpr uint16_t FN_RECAL = 007;
constexpr uint16_t FN_DCLR = 011;
constexpr uint16_t FN_RELEASE = 013;
constexpr uint16_t FN_OFFSET = 015;
constexpr uint16_t FN_RTC = 017;  // return to centerline
constexpr uint16_t FN_PRESET = 021;
constexpr uint16_t FN_PACK = 023;
constexpr uint16_t FN_SEARCH = 031;
constexpr uint16_t FN_TRANSFER = 050;  // and up
constexpr uint16_t FN_WRITE = 061;
constexpr uint16_t FN_READ = 071;

constexpr uint32_t BLOCK = 512;
constexpr uint32_t IO_PAGE = 017760000;
}  // namespace

void Rh70::reset() {
    for (auto &d : _drives)
        d = Drive();
    _cs1 = CS1_DONE;
    _wc = _ba = _cs2 = _db = _bae = 0;
    _iff = _done = false;
}

uint16_t Rh70::attentions() const {
    uint16_t as = 0;
    for (auto i = 0; i < DRIVES; ++i) {
        if (_drives[i].ata)
            as |= 1 << i;
    }
    return as;
}

uint16_t Rh70::status(uint8_t drive) const {
    const auto &d = _drives[drive];
    const auto online = _host.online(drive);
    return (d.ata ? DS_ATA : 0) | (d.er1 ? DS_ERR : 0) |
           (online ? DS_MOL : 0) | DS_DPR | DS_DRY |
           ((online && d.vv) ? DS_VV : 0);
}

uint16_t Rh70::peek(uint8_t offset) const {
    const auto unit = drive();
    const auto d = unit < DRIVES ? &_drives[unit] : nullptr;
    switch (offset) {
    case CS1: {
        const uint16_t tre =
                ((_cs1 & CS1_TRE) || (_cs2 & CS2_ERR)) ? CS1_TRE : 0;
        return _cs1 | tre | ((tre || attentions()) ? CS1_SC : 0) |
               ((_bae << 8) & CS1_A17_16) | CS1_DVA |
               (d ? d->function & CS1_FN : 0);
    }
    case WC:
        return _wc;
    case BA:
        return _ba;
    case CS2:
        return _cs2 | CS2_IR | CS2_OR;
    case DB:
        return _db;
    case BAE:
        return _bae;
    case CS3:
        return _cs1 & CS1_IE;
    case AS:
        return attentions();
    }
    if (d == nullptr)
        return 0;
    switch (offset) {
    case DA:
        return d->da;
    case DS:
        return status(unit);
    case ER1:
        return d->er1;
    case LA:
        return _sector << 6;
    case MR:
        return d->mr;
    case DT:
        return DT_RP06;
    case SN:
        return 020 | (unit + 1);
    case OF:
        return d->of;
    case DC:
        return d->dc;
    case CC:
        return d->cc;
    }
    return 0;  // ER2, ER3, EC1, EC2
}

uint16_t Rh70::read(uint8_t offset) {
    switch (offset) {
    case CS1:
    case WC:
    case BA:
    case CS2:
    case DB:
    case BAE:
    case CS3:
    case AS:
        break;
    default:
        if (drive() >= DRIVES)
            _cs2 |= CS2_NED;
        if (offset == LA && ++_sector == SECTORS)
            _sector = 0;
        break;
    }
    return peek(offset);
}

void Rh70::write(uint8_t offset, uint16_t data) {
    switch (offset) {
    case CS1:
        writeCs1(data, true, true);
        break;
    case WC:
        _wc = data;
        break;
    case BA:
        _ba = data & ~1;
        break;
    case CS2:
        writeCs2(data);
        break;
    case DB:
        _db = data;
        break;
    case BAE:
        _bae = data & 077;
        break;
    case CS3:
        _cs1 = (_cs1 & ~CS1_IE) | (data & CS1_IE);
        break;
    case AS:
        for (auto i = 0; i < DRIVES; ++i) {
            if (data & (1 << i))
                _drives[i].ata = false;
        }
        break;
    default:
        writeDrive(offset, data);
        break;
    }
}

// CS1's high byte takes TRE and BA's bits 17-16, its low byte IE and
// the function, a word both. Another register's byte goes into its word.
void Rh70::writeByte(uint8_t offset, uint8_t data) {
    const uint8_t reg = offset & ~1;
    const bool high = offset & 1;
    if (reg == CS1) {
        writeCs1(high ? data << 8 : data, !high, high);
        return;
    }
    const auto old = peek(reg);
    write(reg, high ? (old & 0377) | (data << 8) : (old & ~0377) | data);
}

// A 1 in TRE clears it and CS2's errors. IE written with DONE requests
// the interrupt; IE alone does not.
void Rh70::writeCs1(uint16_t data, bool low, bool high) {
    if (data & CS1_TRE) {
        _cs1 &= ~CS1_TRE;
        _cs2 &= ~CS2_ERR;
    }
    if (high && (_cs1 & CS1_DONE))
        _bae = (_bae & ~3) | ((data & CS1_A17_16) >> 8);
    if (!low)
        return;
    if ((data & CS1_DONE) && (data & CS1_IE))
        _iff = true;
    _cs1 = (_cs1 & ~CS1_IE) | (data & CS1_IE);
    const auto unit = drive();
    if (unit >= DRIVES) {
        _cs2 |= CS2_NED;
        return;
    }
    const uint16_t function = data & (CS1_FN | CS1_GO);
    if ((data & CS1_GO) && function >= FN_TRANSFER &&
            (_cs1 & CS1_DONE) == 0) {
        _cs2 |= CS2_PGE;
        return;
    }
    _drives[unit].function = function;
    if (data & CS1_GO)
        go(unit);
}

void Rh70::writeCs2(uint16_t data) {
    if (data & CS2_CLR) {
        reset();
        return;
    }
    _cs2 = (_cs2 & ~CS2_RW) | (data & CS2_RW);
}

void Rh70::writeDrive(uint8_t offset, uint16_t data) {
    const auto unit = drive();
    if (unit >= DRIVES) {
        _cs2 |= CS2_NED;
        return;
    }
    auto &d = _drives[unit];
    switch (offset) {
    case DA:
        d.da = data & 017437;  // track 4-0 in the high byte, sector 4-0
        break;
    case MR:
        d.mr = data;
        break;
    case OF:
        d.of = data;
        break;
    case DC:
        d.dc = data & 01777;
        break;
    }
}

// A drive with an error takes only a drive clear. A seek, a search and
// the head moves end with an attention.
void Rh70::go(uint8_t unit) {
    auto &d = _drives[unit];
    const auto function = d.function;
    d.ata = false;
    if (function != FN_DCLR && d.er1) {
        d.er1 |= ER1_ILF;
        d.ata = true;
        return;
    }
    const auto online = _host.online(unit);
    const auto inPack = d.dc < CYLINDERS && (d.da >> 8) < TRACKS &&
                        (d.da & 0377) < SECTORS;
    switch (function) {
    case FN_NOP:
    case FN_RELEASE:
        break;
    case FN_DCLR:
        d.er1 = 0;
        break;
    case FN_PRESET:
        d.dc = d.da = d.of = 0;
        d.vv = true;
        break;
    case FN_PACK:
        d.vv = true;
        break;
    case FN_SEEK:
    case FN_SEARCH:
    case FN_RECAL:
    case FN_OFFSET:
    case FN_RTC:
    case FN_READ:
    case FN_WRITE:
        if (!online) {
            d.er1 |= ER1_UNS;
        } else if (!inPack && function != FN_RECAL) {
            d.er1 |= ER1_IAE;
        } else if (function == FN_READ || function == FN_WRITE) {
            transfer(d, function == FN_WRITE);
            return;
        } else {
            if (function == FN_RECAL)
                d.dc = 0;
            if (function != FN_OFFSET && function != FN_RTC)
                d.cc = d.dc;
            d.seeking = true;
            return;
        }
        d.ata = true;
        if (function >= FN_TRANSFER)
            _cs1 |= CS1_TRE;
        break;
    default:  // unload, write check and the headers' functions
        d.er1 |= ER1_ILF;
        d.ata = true;
        break;
    }
}

// WC is the words left, negative; BA, BAE, DA and DC end past the last
// word and sector. Memory ends where the I/O page starts.
void Rh70::transfer(Drive &d, bool toDisk) {
    _cs1 &= ~(CS1_DONE | CS1_TRE);
    _cs2 &= ~CS2_ERR;
    const uint8_t unit = &d - _drives;
    const uint32_t lbn =
            (uint32_t(d.dc) * TRACKS + (d.da >> 8)) * SECTORS + (d.da & 0377);
    uint32_t addr = (uint32_t(_bae) << 16) | _ba;
    uint32_t bytes = (0200000 - _wc) * 2;
    if (bytes > (BLOCKS - lbn) * BLOCK) {
        bytes = (BLOCKS - lbn) * BLOCK;
        d.er1 |= ER1_AOE;
    }
    if (addr >= IO_PAGE) {
        bytes = 0;
        _cs2 |= CS2_NEM;
    } else if (addr + bytes > IO_PAGE) {
        bytes = IO_PAGE - addr;
        _cs2 |= CS2_NEM;
    }
    if (bytes && !_host.transfer(unit, lbn, addr, bytes, toDisk)) {
        d.er1 |= ER1_UNS;
        bytes = 0;
    }
    _wc += bytes / 2;
    if ((_cs2 & CS2_BAI) == 0) {
        addr += bytes;
        _ba = addr;
        _bae = (addr >> 16) & 077;
    }
    const uint32_t next = lbn + (bytes + BLOCK - 1) / BLOCK;
    d.dc = next / (TRACKS * SECTORS);
    d.da = (((next / SECTORS) % TRACKS) << 8) | (next % SECTORS);
    d.cc = d.dc;
    if (d.er1) {
        d.ata = true;
        _cs1 |= CS1_TRE;
    }
    _done = true;
}

void Rh70::setDone() {
    if ((_cs1 & CS1_DONE) == 0 && (_cs1 & CS1_IE))
        _iff = true;
    _cs1 |= CS1_DONE;
}

bool Rh70::service() {
    auto did = false;
    if (_done) {
        _done = false;
        setDone();
        did = true;
    }
    for (auto &d : _drives) {
        if (d.seeking) {
            d.seeking = false;
            d.ata = true;
            did = true;
        }
    }
    return did;
}

bool Rh70::requesting() const {
    const auto cs1 = peek(CS1);
    return _iff || ((cs1 & CS1_SC) && (cs1 & CS1_DONE) && (cs1 & CS1_IE));
}

void Rh70::acknowledge() {
    _cs1 &= ~CS1_IE;
    _iff = false;
}

}  // namespace pdp11
}  // namespace debugger

// Local Variables:
// mode: c++
// c-basic-offset: 4
// tab-width: 4
// End:
// vim: set ft=cpp et ts=4 sw=4:
