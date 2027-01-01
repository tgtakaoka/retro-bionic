#include "mems.h"
#include "debugger.h"

#ifdef WITH_ASSEMBLER
#include <asm_base.h>
#endif
#ifdef WITH_DISASSEMBLER
#include <dis_base.h>
#endif
#include <dis_memory.h>

namespace debugger {

namespace {

union {
    uint8_t BYTE[DmaMemory::MEM_SIZE];
    uint16_t WORD[DmaMemory::MEM_SIZE / sizeof(uint16_t)];
} DMA_MEMORY DMAMEM;

union {
    uint8_t BYTE[ExtMemory::MEM_SIZE];
    uint16_t WORD[ExtMemory::MEM_SIZE / sizeof(uint16_t)];
} EXT_MEMORY EXTMEM;

}  // namespace

uint8_t *DmaMemory::byteAt(uint32_t addr) {
    return addr < MEM_SIZE ? &DMA_MEMORY.BYTE[addr] : nullptr;
}

uint16_t DmaMemory::read_byte(uint32_t byte_addr) const {
    return byte_addr < MEM_SIZE ? DMA_MEMORY.BYTE[byte_addr] : 0;
}

void DmaMemory::write_byte(uint32_t byte_addr, uint16_t data) const {
    if (byte_addr < MEM_SIZE)
        DMA_MEMORY.BYTE[byte_addr] = data;
}

uint16_t DmaMemory::read_word(uint32_t word_addr) const {
    constexpr auto WORD_SIZE = MEM_SIZE / sizeof(uint16_t);
    return word_addr < WORD_SIZE ? DMA_MEMORY.WORD[word_addr] : 0;
}

void DmaMemory::write_word(uint32_t word_addr, uint16_t data) const {
    constexpr auto WORD_SIZE = MEM_SIZE / sizeof(uint16_t);
    if (word_addr < WORD_SIZE)
        DMA_MEMORY.WORD[word_addr] = data;
}

uint16_t ExtMemory::read_byte(uint32_t byte_addr) const {
    return byte_addr < MEM_SIZE ? EXT_MEMORY.BYTE[byte_addr] : 0;
}

void ExtMemory::write_byte(uint32_t byte_addr, uint16_t data) const {
    if (byte_addr < MEM_SIZE)
        EXT_MEMORY.BYTE[byte_addr] = data;
}

uint16_t ExtMemory::read_word(uint32_t word_addr) const {
    constexpr auto WORD_SIZE = MEM_SIZE / sizeof(uint16_t);
    return word_addr < WORD_SIZE ? EXT_MEMORY.WORD[word_addr] : 0;
}

void ExtMemory::write_word(uint32_t word_addr, uint16_t data) const {
    constexpr auto WORD_SIZE = MEM_SIZE / sizeof(uint16_t);
    if (word_addr < WORD_SIZE)
        EXT_MEMORY.WORD[word_addr] = data;
}

namespace {
void writeBackBytes(uint8_t *mem, uint32_t size, uint32_t at, uint32_t len) {
    if (at < size)
        arm_dcache_flush(mem + at, len < size - at ? len : size - at);
}
}  // namespace

void DmaMemory::writeBack(uint32_t byte_addr, uint32_t len) const {
    writeBackBytes(DMA_MEMORY.BYTE, MEM_SIZE, byte_addr, len);
}

void ExtMemory::writeBack(uint32_t byte_addr, uint32_t len) const {
    writeBackBytes(EXT_MEMORY.BYTE, MEM_SIZE, byte_addr, len);
}

Mems::Area DmaMemory::cacheArea() const {
    return {EXT_MEMORY.BYTE, ExtMemory::MEM_SIZE};
}

Mems::Area ExtMemory::extArea(uint32_t begin, uint32_t end) {
    if (end > MEM_SIZE)
        end = MEM_SIZE;
    if (begin >= end)
        return {nullptr, 0};
    return {EXT_MEMORY.BYTE + begin, end - begin};
}

// Everything above the last address, in bytes.
Mems::Area ExtMemory::cacheArea() const {
    const auto used = uint64_t(maxAddr()) + 1;
    const auto bytes = used * addressUnit();
    return extArea(bytes < MEM_SIZE ? bytes : MEM_SIZE, MEM_SIZE);
}

Mems::Mems(Endian endian, bool wordAccess)
    : _endian(endian),
      _wordAccess(wordAccess)
#ifdef WITH_ASSEMBLER
      ,
      _assembler(nullptr)
#endif
#ifdef WITH_DISASSEMBLER
      ,
      _disassembler(nullptr)
#endif
{
}

Mems::~Mems() {
#ifdef WITH_ASSEMBLER
    delete _assembler;
#endif
#ifdef WITH_DISASSEMBLER
    delete _disassembler;
#endif
}

uint16_t Mems::read16(uint32_t byte_addr) const {
    return _endian == ENDIAN_BIG ? raw_read16be(byte_addr)
                                 : raw_read16le(byte_addr);
}

uint16_t Mems::raw_read16be(uint32_t byte_addr) const {
    auto data = read_byte(byte_addr + 0) << 8;
    data |= read_byte(byte_addr + 1);
    return data;
}

uint16_t Mems::raw_read16le(uint32_t byte_addr) const {
    auto data = read_byte(byte_addr + 1) << 8;
    data |= read_byte(byte_addr + 0);
    return data;
}

void Mems::write16(uint32_t byte_addr, uint16_t data) const {
    if (_endian == ENDIAN_BIG) {
        raw_write16be(byte_addr, data);
    } else {
        raw_write16le(byte_addr, data);
    }
}

void Mems::raw_write16be(uint32_t byte_addr, uint16_t data) const {
    write_byte(byte_addr + 0, hi(data));
    write_byte(byte_addr + 1, lo(data));
}

void Mems::raw_write16le(uint32_t byte_addr, uint16_t data) const {
    write_byte(byte_addr + 0, lo(data));
    write_byte(byte_addr + 1, hi(data));
}

void Mems::ProtectArea::set(uint32_t begin, uint32_t end) {
    _begin = begin;
    _end = end;
}

bool Mems::ProtectArea::readOnly(uint32_t addr) const {
    return addr >= _begin && addr <= _end;
}

void Mems::ProtectArea::print() const {
    cli.print(_name);
    cli.print(" area: ");
    if (_begin < _end) {
        uint8_t digits = 4;
        while (Debugger.target().maxAddr() >> (digits * 4))
            ++digits;
        cli.printHex(_begin, digits);
        cli.print('-');
        cli.printlnHex(_end, digits);
    } else {
        cli.println("none");
    }
}

namespace {

void printSpaces(uint_fast8_t n) {
    for (uint_fast8_t i = 0; i < n; ++i)
        cli.print(' ');
}

}  // namespace

uint8_t Mems::addressWidth() const {
#ifdef WITH_DISASSEMBLER
    if (_disassembler)
        return _disassembler->config().addressWidth();
#endif
    return 16;
}

uint8_t Mems::addressUnit() const {
#ifdef WITH_DISASSEMBLER
    if (_disassembler)
        return _disassembler->config().addressUnit();
#endif
    return 1;
}

uint8_t Mems::opCodeWidth() const {
#ifdef WITH_DISASSEMBLER
    if (_disassembler)
        return _disassembler->config().opCodeWidth();
#endif
    return 8;
}

bool Mems::wordDump() const {
    return opCodeWidth() == 16 || addressUnit() == 2 || wordAccess();
}

uint8_t Mems::listRadix() const {
#ifdef WITH_DISASSEMBLER
    if (_disassembler)
        return _disassembler->listRadix();
#endif
    return 16;
}

void Mems::isPrint(const uint8_t *data, char buf[2]) const {
    buf[0] = isprint(data[0]) ? data[0] : '.';
    buf[1] = isprint(data[1]) ? data[1] : '.';
}

/** Returns the number of columns to print |len| bytes data */
uint8_t Mems::dataColumns(uint8_t len) const {
    const auto bits = opCodeWidth();
    const auto unit = addressUnit();
    // if |len| is odd, |count| is rounded down.
    const auto count = (bits == 16 || unit == 2) ? len / 2 : len;
    return (1 + Debugger::numDigits(bits, listRadix())) * count;
}

void Mems::printAddress(uint32_t addr) const {
    const auto radix = listRadix();
    cli.printNum(addr, radix, Debugger::numDigits(addressWidth(), radix));
    cli.print(':');
}

/** Print |len| bytes data from |buf[start]| until |buf[start+len]| */
void Mems::dump(
        const uint8_t *buf, uint_fast8_t start, uint_fast8_t len) const {
    const auto radix = listRadix();
    const auto bits = opCodeWidth();
    const auto digits = Debugger::numDigits(bits, radix);
    const auto unit = addressUnit();
    const auto chunk = (bits == 16 || unit == 2) ? 2 : 1;
    if (bits == 16 && start % 2 != 0) {
        printSpaces(1 + digits / 2);
        cli.printNum(buf[start++], radix, digits / 2);
        len--;
    }
    for (uint_fast8_t i = 0; i + chunk <= len;) {
        printSpaces(1);
        if (chunk == 2) {
            uint16_t data;
            if (_endian == ENDIAN_BIG) {
                data = uint16(buf[start + i + 0], buf[start + i + 1]);
            } else {
                data = uint16(buf[start + i + 1], buf[start + i + 0]);
            }
            if (bits == 12)
                data &= 07777;
            cli.printNum(data, radix, digits);
            i += 2;
        } else {
            cli.printNum(buf[start + i++], radix, digits);
        }
    }
    if (bits == 16 && (start + len) % 2 != 0) {
        printSpaces(1);
        cli.printNum(buf[start + len - 1], radix, digits / 2);
        printSpaces(digits / 2);
    }
}

void Mems::dumpMemory(uint32_t addr, uint16_t len, bool prog) const {
    const auto start = addr;
    const auto addrMax = prog ? maxAddr() : maxData();
    auto end = addr + len;
    if (end > addrMax)
        end = addrMax + 1;
    const auto unit = addressUnit();
    // Quantize address to a multiple of 8 or 16.
    const auto chunk = wordDump() ? 2 : 1;
    const auto step = 16 / unit;
    for (addr &= ~(step - 1); addr < end; addr += step) {
        printAddress(addr);
        const auto head = (addr < start) ? start - addr : 0;
        const auto tail = (end < addr + step) ? addr + step - end : 0;
        const auto count = step - head - tail;
        // Read 16 bytes into |buf|.
        uint8_t buf[16];
        for (auto n = 0; n < 16; n += chunk) {
            const auto a = addr + n / unit;
            if (a >= start && a < end) {
                if (chunk == 1) {
                    buf[n] = prog ? get_prog(a) : get_data(a);
                } else {
                    const auto data = prog ? get_prog(a) : get_data(a);
                    if (_endian == ENDIAN_BIG) {
                        buf[n + 0] = hi(data);
                        buf[n + 1] = lo(data);
                    } else {
                        buf[n + 0] = lo(data);
                        buf[n + 1] = hi(data);
                    }
                }
            }
        }
        printSpaces(dataColumns(head * unit));
        dump(buf, head * unit, count * unit);
        printSpaces(dataColumns(tail * unit));
        printSpaces(1);
        printSpaces(head * chunk);
        for (auto n = 0; n < 16; n += unit) {
            const auto a = addr + n / unit;
            if (a >= start && a < end) {
                if (unit == 1) {
                    const char c = isprint(buf[n]) ? buf[n] : '.';
                    cli.print(c);
                } else {
                    char chars[2];
                    isPrint(buf + n, chars);
                    cli.print(chars[0]);
                    cli.print(chars[1]);
                }
            }
        }
        cli.println();
    }
}

void Mems::writeMemory(uint32_t addr, const uint16_t *buffer, uint_fast8_t len,
        bool prog) const {
    const auto access16 = wordAccess() && addressUnit() == 1;
    for (uint_fast8_t i = 0; i < len;) {
        auto data = buffer[i++];
        if (access16) {
            const auto next = (i < len) ? buffer[i++] : 0;
            if (endian() == ENDIAN_BIG) {
                data <<= 8;
                data |= next;
            } else {
                data |= next << 8;
            }
        }
        if (prog) {
            put_prog(addr++, data);
        } else {
            put_data(addr++, data);
        }
        if (access16)
            addr++;  // the pair just written spans two addresses
    }
}

uint_fast8_t Mems::get_code(uint32_t byte_addr) const {
    const auto unit = addressUnit();
    const auto addr = byte_addr / unit;
    const auto data = get_prog(addr);
    if (unit == 1 && !wordAccess())
        return data;
    if (_endian == ENDIAN_BIG) {
        return (byte_addr & 1) == 0 ? hi(data) : lo(data);
    } else {
        return (byte_addr & 1) == 0 ? lo(data) : hi(data);
    }
}

#ifdef WITH_DISASSEMBLER
libasm::Disassembler *Mems::disassembler() const {
    auto dis = _disassembler;
    if (dis)
        dis->setCpu(Debugger.target().cpu());
    return dis;
}

struct DisMemory final : libasm::DisMemory {
    DisMemory(const Mems *mems, uint32_t max_byte_addr)
        : libasm::DisMemory(0), _mems(mems), _max_byte_addr(max_byte_addr) {}
    const Mems *_mems;
    const uint32_t _max_byte_addr;

    bool hasNext() const override { return address() <= _max_byte_addr; }
    void setAddress(uint32_t byte_addr) { resetAddress(byte_addr); }
    uint8_t nextByte() override { return _mems->get_code(address()); }
};
#endif

// Prints |insn|'s bytes [from, to) at their address, the name and the
// operands on the first line; |bytes| false leaves the bytes out.
void Mems::printInsn(const libasm::Disassembler *dis, const libasm::Insn &insn,
        const char *operands, uint8_t from, uint8_t to, bool bytes,
        uint32_t base) const {
    constexpr auto chunk = 6;
    const auto unit = addressUnit();
    const auto nameWidth = dis->config().nameMax() + 1;
    const auto codeMax = dis->config().codeMax();
    const auto step = codeMax < chunk ? codeMax : chunk;
    for (auto i = from; i < to; i += step) {
        printAddress(base + insn.address() + i / unit);
        auto len = to - i;
        if (len >= step)
            len = step;
        if (bytes) {
            dump(insn.bytes(), i, len);
        } else {
            len = 0;
        }
        if (len < step)
            printSpaces(dataColumns(step - len));
        if (i == from) {
            printSpaces(2);
            cli.printStr(insn.name(), -nameWidth);
            cli.printStr(operands);
        }
        cli.println();
        if (!bytes)
            break;
    }
}

uint32_t Mems::disassemble(uint32_t addr, uint8_t numInsn) const {
#ifdef WITH_DISASSEMBLER
    auto dis = disassembler();
    if (dis) {
        const auto unit = addressUnit();
        dis->setOption("uppercase", "true");
        DisMemory mem(this, (maxAddr() + 1) * unit - 1);
        uint16_t num = 0;
        while (num < numInsn) {
            char operands[80];
            libasm::Insn insn(addr);
            mem.setAddress(addr * unit);
            dis->decode(mem, insn, operands, sizeof(operands));
            // A continuation splits the instruction at continueOffset, and a
            // second decode names the rest: CP1600's SDBD, or the 8086's WAIT
            // before an instruction it doesn't merge with. At 0 the two share
            // the bytes, as a TMS320C3x parallel pair does.
            const auto at = insn.hasContinue() ? insn.continueOffset() : 0;
            printInsn(dis, insn, operands, 0, at ? at : insn.length(), true);
            if (insn.hasContinue()) {
                dis->decode(mem, insn, operands, sizeof(operands));
                printInsn(dis, insn, operands, at, at ? insn.length() : 1,
                        at != 0);
            }
            if (insn.getError()) {
                cli.print("Error: ");
                cli.printStr_P(insn.errorText_P());
                if (*insn.errorAt()) {
                    cli.print(" at '");
                    cli.printStr(insn.errorAt());
                    cli.print('\'');
                }
                cli.println();
            }
            // NO_MEMORY leaves the length 0; step past it so a caller
            // walking by the returned address can't loop.
            const auto len = insn.length() / unit;
            addr += len ? len : 1;
            if (insn.getError() == libasm::NO_MEMORY || addr > maxAddr())
                break;
            ++num;
        }
    }
#endif
    return addr;
}

#ifdef WITH_ASSEMBLER
libasm::Assembler *Mems::assembler() const {
    auto as = _assembler;
    if (as)
        as->setCpu(Debugger.target().cpu());
    return as;
}
#endif

uint32_t Mems::assemble(uint32_t addr, const char *line) const {
#ifdef WITH_ASSEMBLER
    auto as = assembler();
    if (as) {
        libasm::Insn insn(addr);
        as->encode(line, insn);
        if (insn.getError()) {
            cli.print("Error: ");
            cli.print(insn.errorText_P());
            if (*insn.errorAt()) {
                cli.print(" at '");
                cli.printStr(insn.errorAt());
                cli.print('\'');
            }
            cli.println();
        } else {
            put_code(insn.address(), insn.bytes(), insn.length());
            disassemble(insn.address(), 1);
            addr += insn.length();
        }
    }
#endif
    return addr;
}

void Mems::put_code(
        uint32_t addr, const uint8_t *bytes, uint_fast8_t len) const {
    const auto unit = addressUnit();
    // A byte-addressed memory accessed a word at a time cannot store a
    // byte alone; merge it into the word holding it, picking the half
    // as get_code() does.
    const auto merge = unit == 1 && wordAccess();
    for (uint_fast8_t i = 0; i < len; i += unit, addr++) {
        uint16_t word;
        if (unit != 1) {
            word = _endian == ENDIAN_BIG ? uint16(bytes[i], bytes[i + 1])
                                         : uint16(bytes[i + 1], bytes[i]);
        } else if (merge) {
            const auto data = get_prog(addr);
            const auto even = (addr & 1) == 0;
            if (_endian == ENDIAN_BIG) {
                word = even ? uint16(bytes[i], lo(data))
                            : uint16(hi(data), bytes[i]);
            } else {
                word = even ? uint16(hi(data), bytes[i])
                            : uint16(bytes[i], lo(data));
            }
        } else {
            word = bytes[i];
        }
        put_prog(addr, word);
    }
}

}  // namespace debugger

// Local Variables:
// mode: c++
// c-basic-offset: 4
// tab-width: 4
// End:
// vim: set ft=cpp et ts=4 sw=4:
