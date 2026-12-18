/**
 *  The Controller can accept commands represented by one letter.
 *
 *  R - reset CPU.
 *  d - dump data memory. addr [length]
 *  D - disassemble
 *  A - assemble
 *  m - read/write data memory
 *  M - read/write program memory
 *  c - fill data memory
 *  C - fill program memory
 *  p - dump program memory. addr [length]
 *  P - show/set the target's memory area
 *  B - set break point
 *  b - show/clear break point
 *  r - print CPU registers
 *  = - set CPU register
 *  S - step one instruction with printing bus cycles
 *  G - Go, continuously run CPU
 *  g - Go until address
 *  F - list files in SD card
 *  L - load Intel Hex/Motorola S-record file
 *  O - mount/unmount disk image
 *  Y - YMODEM a file to/from the SD card, delete one
 *  U - upload Intel Hex/Motorola S-record
 *  I - show/select I/O device, turn one off
 *  W - write identity EEPROM
 *  V - toggle verbose bus cycle printing
 *  ? - print help
 *
 *  HELP2 below lists them all but K and the build-option commands, with
 *  each command's arguments.
 */

#include "debugger.h"
#include <stdlib.h>
#include <strings.h>
#include "device.h"

#if defined(ENABLE_SDCARD)
#include <SD.h>
#include "disk.h"
#include "disk_image.h"
#include "disk_cache.h"
#include "watchdog.h"
#include "ymodem.h"
#endif

namespace debugger {

struct Debugger Debugger;
libcli::Cli cli;
#if defined(ENABLE_LOGGER)
libcli::Cli logger;
#endif

using State = libcli::State;

namespace {

constexpr char HELP1[] = "\r\n";
// "  R              : reset the target " + cpuName() fills the gap between the
// two, since the name is only known at runtime.
// One line per command, its arguments if any, aligned on ':'. Kept in
// the order a session actually goes: reset, load, run, break/step,
// registers, examine, id.
constexpr char HELP2[] =
        "  U              : upload Intel HEX / S-record (^C to end)\r\n"
#if defined(ENABLE_SDCARD)
        "  F [path]       : list files on SD card\r\n"
        "  L file         : load an Intel HEX / S-record file from card\r\n"
        "  O [drive [file]]: list disks, mount file on drive, unmount drive\r\n"
        "  O sync         : write the disk cache's dirty blocks to the card\r\n"
        "  O cache [on|off|through|back]\r\n"
        "                 : show the disk cache, turn it, set its write policy\r\n"
        "  Y put [file [offset [size]]]\r\n"
        "                 : receive a file by YMODEM onto the card, at offset;\r\n"
        "                   the sender names it when file is left out\r\n"
        "  Y get file [offset [len]]\r\n"
        "                 : send a card file by YMODEM\r\n"
        "  Y crc file [chunk]\r\n"
        "                 : the file's size and CRC-32 per chunk (default 1000)\r\n"
        "                   Y takes its numbers in hexadecimal\r\n"
        "  Y rm file      : delete a card file, unless a drive holds it\r\n"
#endif
        "  G [n]          : run freely, backtrace last n lines (default: all)\r\n"
        "  g addr [n]     : run until addr (a one-shot breakpoint), same backtrace\r\n"
        "  B addr         : set a breakpoint\r\n"
        "  b [index]      : list breakpoints, clear one\r\n"
        "  S              : step one instruction\r\n"
        "\r\n"
        "  r              : print registers\r\n"
        "  = reg value    : set a register (unknown name lists valid names)\r\n"
        "  d addr [len]   : dump data memory (len defaults to 16)\r\n"
        "  p addr [len]   : dump program memory (len defaults to 16)\r\n"
#ifdef WITH_DISASSEMBLER
        "  D addr [n]     : disassemble n instructions (default 20)\r\n"
#endif
        "  m addr byte... : write & dump data memory, 16 bytes max\r\n"
        "  M addr byte... : write & dump program memory, 16 bytes max\r\n"
        "  c addr n v...  : fill data memory, n times v... (16 max)\r\n"
        "  C addr n v...  : fill program memory, likewise\r\n"
#ifdef WITH_ASSEMBLER
        "  A addr         : assemble, one line at a time until empty\r\n"
#endif
        "\r\n"
        "  I              : list the I/O devices; Enter at which? changes none\r\n"
        "  I dev [addr]   : select or turn on an I/O device, optionally its base\r\n"
        "  I -dev         : turn an I/O device off\r\n"
        "  I dev addr rx [tx]\r\n"
        "                 : likewise, and its Rx and Tx interrupt vectors\r\n"
        "                   (0: none; tx defaults to rx)\r\n"
        "  P [from to]    : show, or set, the target's memory area\r\n"
        "  W +identity    : write identity EEPROM\r\n"
        "  V              : toggle verbose bus-cycle printing\r\n"
#ifdef STRESS_HALTGO
        "  y [n]          : yield on one in n halt polls (default 1)\r\n"
#endif
        "  ?              : this help\r\n"
        "\r\n";
// The rest of the HALT button's entry, whose first line help() prints
// with the CPU's name.
constexpr char HELP3[] =
        "                   held at power up skips the identity EEPROM check, to recover\r\n"
        "                   from a bad identity EEPROM";

// Identity and firmware version.
void banner() {
    cli.println();
    cli.print("* Bionic");
    Identity::printIdentity();
    cli.print(" * ");
    cli.println(VERSION_TEXT);
}

// If the last boot ended in a fault, the crash report the core kept.
// Shown before every prompt: only a power cycle, not 'R', clears it.
void crashStatus() {
    if (CrashReport) {
        cli.println("Board status:");
        Console.print(CrashReport);
        cli.println("(power cycle to clear)");
    }
}

// '?': identity, current registers, then the full command list.
void help() {
    banner();
    auto &target = Debugger.target();
    target.printRegisters();
    const auto name = target.cpuName();
    const auto cpu = (name != nullptr && *name != 0) ? name : "CPU";
    cli.print(HELP1);
    cli.print("  R              : reset the target ");
    cli.println(cpu);
    cli.print(HELP2);
    cli.print("  HALT button    : stop a free running ");
    cli.println(cpu);
    cli.println(HELP3);
#if defined(USB_DUAL_SERIAL) || defined(USB_TRIPLE_SERIAL)
    cli.print("  2nd USB serial : send any byte to stop a free running ");
    cli.println(cpu);
#endif
}

void commandHandler(char c, uintptr_t) {
    Debugger.exec(c);
}

void printPrompt() {
    crashStatus();
    cli.print("> ");
    cli.readLetter(commandHandler, 0);
}

uint32_t last_addr;
uint16_t last_length;
uint32_t go_addr;
constexpr auto MEMORY_LEN = 16;
uint16_t mem_buffer[MEMORY_LEN];
// Each cli callback's |extra| tags the prompt it answers: an index into
// |mem_buffer| for data or program memory, or one of the fields below.
static constexpr uintptr_t DATA_MEMORY(int index) {
    return static_cast<uintptr_t>(index);
}
static constexpr uintptr_t PROG_MEMORY(int index) {
    return static_cast<uintptr_t>(index + MEMORY_LEN);
}
static constexpr int TO_INDEX(uintptr_t extra) {
    return static_cast<int>(extra % MEMORY_LEN);
}
constexpr auto DATA_ADDR = PROG_MEMORY(MEMORY_LEN);
constexpr auto DATA_LEN = DATA_ADDR + 1;
constexpr auto PROG_ADDR = DATA_LEN + 1;
constexpr auto PROG_LEN = PROG_ADDR + 1;
constexpr auto PROG_END = PROG_LEN + 1;

char str_buffer[40];

void handleDump(uint32_t value, uintptr_t extra, State state) {
    const auto radix = Debugger.target().inputRadix();
    if (state == State::CLI_DELETE) {
        cli.backspace();
        if (extra == DATA_LEN) {
            const auto maxData = Debugger.target().maxData();
            cli.readNum(handleDump, DATA_ADDR, radix, maxData, last_addr);
        } else {
            const auto maxAddr = Debugger.target().maxAddr();
            cli.readNum(handleDump, PROG_ADDR, radix, maxAddr, last_addr);
        }
        return;
    }
    if (state != State::CLI_CANCEL) {
        if (extra == DATA_ADDR || extra == PROG_ADDR) {
            last_addr = value;
            if (state == State::CLI_SPACE) {
                extra = (extra == DATA_ADDR) ? DATA_LEN : PROG_LEN;
                cli.readNum(handleDump, extra, radix, UINT16_MAX);
                return;
            }
            last_length = 16;
        } else {
            last_length = value;
        }
        cli.println();
        const auto prog = extra >= PROG_ADDR;
        Debugger.target().dumpMemory(last_addr, last_length, prog);
        last_addr += last_length;
    }
    printPrompt();
}

#ifdef WITH_DISASSEMBLER
// 'D addr [n]': n defaults to 20, whether left out or typed as 0; an
// unlimited disassembly has no use, unlike 'G'/'g''s backtrace.
void handleDisassemble(uint32_t value, uintptr_t extra, State state) {
    const auto maxAddr = Debugger.target().maxAddr();
    const auto radix = Debugger.target().inputRadix();
    if (state == State::CLI_CANCEL)
        goto cancel;
    if (state == State::CLI_DELETE) {
        if (extra == MEMORY_LEN) {
            cli.backspace();
            cli.readNum(
                    handleDisassemble, PROG_ADDR, radix, maxAddr, last_addr);
        }
        return;
    }
    if (extra == PROG_ADDR) {
        last_addr = value;
        if (state == State::CLI_SPACE) {
            cli.readDec(handleDisassemble, MEMORY_LEN, UINT16_MAX);
            return;
        }
        value = 20;
    }
    cli.println();
    last_addr = Debugger.target().disassemble(last_addr, value ? value : 20);
cancel:
    printPrompt();
}
#endif

void handleMemory(uint32_t value, uintptr_t extra, State state) {
    const auto radix = Debugger.target().inputRadix();
    const auto unit = Debugger.target().addressUnit();
    const auto bits = Debugger.target().opCodeWidth();
    const auto maxValue =
            (unit == 1) ? UINT8_MAX : (bits == 12 ? 07777 : UINT16_MAX);
    if (state == State::CLI_DELETE) {
        if (extra == DATA_ADDR || extra == PROG_ADDR)
            return;
        cli.backspace();
        auto index = TO_INDEX(extra);
        if (index == 0) {
            if (extra >= PROG_MEMORY(0)) {
                const auto maxAddr = Debugger.target().maxAddr();
                cli.readNum(handleMemory, PROG_ADDR, radix, maxAddr, last_addr);
            } else {
                const auto maxData = Debugger.target().maxData();
                cli.readNum(handleMemory, DATA_ADDR, radix, maxData, last_addr);
            }
        } else {
            index--;
            const auto prev = (extra >= PROG_MEMORY(index))
                                      ? PROG_MEMORY(index)
                                      : DATA_MEMORY(index);
            cli.readNum(handleMemory, prev, radix, maxValue, mem_buffer[index]);
        }
        return;
    }
    if (state != State::CLI_CANCEL) {
        if (extra == DATA_ADDR) {
            last_addr = value;
            cli.readNum(handleMemory, DATA_MEMORY(0), radix, maxValue);
            return;
        }
        if (extra == PROG_ADDR) {
            last_addr = value;
            cli.readNum(handleMemory, PROG_MEMORY(0), radix, maxValue);
            return;
        }
        auto index = TO_INDEX(extra);
        mem_buffer[index++] = value;
        if (state == State::CLI_SPACE) {
            if (index < MEMORY_LEN) {
                cli.readNum(handleMemory, extra + 1, radix, maxValue);
                return;
            }
        }
        cli.println();
        const auto prog = extra >= PROG_MEMORY(0);
        Debugger.target().writeMemory(last_addr, mem_buffer, index, prog);
        Debugger.target().dumpMemory(last_addr, index, prog);
        last_addr += index;
    }
    printPrompt();
}

void printAddr(uint32_t addr) {
    const auto bits = Debugger.target().addressWidth();
    const auto radix = Debugger.target().inputRadix();
    cli.printNum(addr, radix, Debugger::numDigits(bits, radix));
}

// 'c'/'C' addr count v...: write the values |count| times from |addr|.
constexpr auto FILL_ADDR = PROG_END + 1;
constexpr auto FILL_COUNT = FILL_ADDR + 1;
constexpr uintptr_t FILL_VALUE(int index) {
    return FILL_COUNT + 1 + index;
}
bool fill_prog;
uint32_t fill_count;

void handleFill(uint32_t value, uintptr_t extra, State state) {
    const auto radix = Debugger.target().inputRadix();
    const auto unit = Debugger.target().addressUnit();
    const auto bits = Debugger.target().opCodeWidth();
    const auto maxValue =
            (unit == 1) ? UINT8_MAX : (bits == 12 ? 07777 : UINT16_MAX);
    const auto maxAddr = fill_prog ? Debugger.target().maxAddr()
                                   : Debugger.target().maxData();
    if (state == State::CLI_DELETE) {
        if (extra == FILL_ADDR)
            return;
        cli.backspace();
        if (extra == FILL_COUNT) {
            cli.readNum(handleFill, FILL_ADDR, radix, maxAddr, last_addr);
        } else if (extra == FILL_VALUE(0)) {
            cli.readNum(handleFill, FILL_COUNT, radix, maxAddr + 1, fill_count);
        } else {
            const auto index = extra - FILL_VALUE(1);
            cli.readNum(handleFill, FILL_VALUE(index), radix, maxValue,
                    mem_buffer[index]);
        }
        return;
    }
    if (state == State::CLI_CANCEL)
        goto cancel;
    if (extra == FILL_ADDR || extra == FILL_COUNT) {
        if (state != State::CLI_SPACE)
            goto cancel;
        if (extra == FILL_ADDR) {
            last_addr = value;
            cli.readNum(handleFill, FILL_COUNT, radix, maxAddr + 1);
        } else {
            fill_count = value;
            cli.readNum(handleFill, FILL_VALUE(0), radix, maxValue);
        }
        return;
    }
    {
        auto index = extra - FILL_VALUE(0);
        mem_buffer[index++] = value;
        if (state == State::CLI_SPACE && index < MEMORY_LEN) {
            cli.readNum(handleFill, extra + 1, radix, maxValue);
            return;
        }
        cli.println();
        auto addr = last_addr;
        for (uint32_t i = 0; i < fill_count && addr <= maxAddr; ++i) {
            const auto len = (maxAddr - addr + 1 < index) ? maxAddr - addr + 1
                                                          : index;
            Debugger.target().writeMemory(addr, mem_buffer, len, fill_prog);
            addr += len;
        }
        if (addr != last_addr) {
            printAddr(last_addr);
            cli.print('-');
            printAddr(addr - 1);
            cli.println();
        }
        last_addr = addr;
    }
cancel:
    printPrompt();
}

#ifdef WITH_ASSEMBLER
void handleAssembleLine(char *line, uintptr_t, State state) {
    if (state == State::CLI_CANCEL || *line == 0) {
        cli.println("end");
        printPrompt();
        return;
    }
    cli.println();
    last_addr = Debugger.target().assemble(last_addr, line);
    printAddr(last_addr);
    cli.print("? ");
    cli.readLine(handleAssembleLine, 0, str_buffer, sizeof(str_buffer));
}

void handleAssembler(uint32_t value, uintptr_t extra, State state) {
    if (state == State::CLI_DELETE)
        return;
    if (state == State::CLI_CANCEL) {
        printPrompt();
        return;
    }
    cli.println();
    printAddr(last_addr = value);
    cli.print("? ");
    cli.readLine(handleAssembleLine, 0, str_buffer, sizeof(str_buffer));
}

#endif

void handleGoUntil(uint32_t value, uintptr_t extra, State state);

// An empty Enter means an unlimited backtrace, the default; a literal 0
// means print none of it. Both report value 0 from readDec, so
// wasNumberEmpty() is what tells them apart.
void handleGoLines(uint32_t value, uintptr_t extra, State state) {
    if (state == State::CLI_DELETE) {
        // Back over the space into the address.
        cli.backspace();
        cli.readNum(handleGoUntil, 0, Debugger.target().inputRadix(),
                Debugger.target().maxAddr(), go_addr);
        return;
    }
    if (state != State::CLI_CANCEL) {
        cli.println();
        Debugger.breakPoints().setTemp(go_addr);
        Debugger.go(cli.wasNumberEmpty() ? UINT32_MAX : value);
    }
    printPrompt();
}

// 'g addr [n]': a space after the address chains to the optional line
// limit, the same way 'D addr [n]' chains to its count.
void handleGoUntil(uint32_t value, uintptr_t extra, State state) {
    if (state == State::CLI_DELETE)
        return;
    if (state == State::CLI_SPACE) {
        go_addr = value;
        cli.readDec(handleGoLines, 0, UINT32_MAX);
        return;
    }
    if (state == State::CLI_NEWLINE) {
        go_addr = value;
        cli.println();
        Debugger.breakPoints().setTemp(go_addr);
        Debugger.go(UINT32_MAX);
    }
    printPrompt();
}

// 'G [n]': Enter alone means an unlimited backtrace, as for 'g'.
void handleGo(uint32_t value, uintptr_t extra, State state) {
    if (state == State::CLI_DELETE)
        return;
    if (state != State::CLI_CANCEL) {
        cli.println();
        Debugger.go(cli.wasNumberEmpty() ? UINT32_MAX : value);
    }
    printPrompt();
}

#ifdef TUNE_CLOCK
void printClockInput() {
    cli.print("Clock input ");
    cli.printDec(Debugger.target().clockInput());
    cli.println(" Hz");
}

void handleClockInput(uint32_t value, uintptr_t, State state) {
    if (state == State::CLI_DELETE)
        return;
    if (state != State::CLI_CANCEL) {
        cli.println();
        if (!cli.wasNumberEmpty() &&
                !Debugger.target().setClockInput(value * 1000))
            cli.println("?clock: not taken");
        printClockInput();
    }
    printPrompt();
}
#endif

#ifdef STRESS_HALTGO
void handleYield(uint32_t value, uintptr_t extra, State state) {
    if (state == State::CLI_DELETE)
        return;
    if (state != State::CLI_CANCEL) {
        if (!cli.wasNumberEmpty())
            Pins::setYieldInterval(value);
        cli.println();
        cli.print("Yield on one in ");
        cli.printDec(Pins::yieldInterval());
        cli.println(" halt polls");
    }
    printPrompt();
}
#endif

#if defined(ENABLE_SDCARD)
void listDirectory(File dir) {
    const auto path = dir.name();
    const auto root = strcmp(path, "/") == 0;
    while (true) {
        auto entry = dir.openNextFile();
        if (!entry)
            break;
        if (!root) {
            cli.print(path);
            cli.print('/');
        }
        const auto name = entry.name();
        if (entry.isDirectory()) {
            cli.printStr(name);
            cli.println('/');
        } else {
            cli.printStr(name, -20);
            cli.printlnDec(entry.size(), 6);
        }
        entry.close();
    }
}

void handleFileListing(char *line, uintptr_t extra, State state) {
    if (state == State::CLI_CANCEL) {
        printPrompt();
        return;
    }
    cli.println();
    SD.begin(BUILTIN_SDCARD);
    const auto path = *line ? line : "/";
    auto dir = SD.open(path);
    listDirectory(dir);
    dir.close();
    printPrompt();
}
#endif

uint8_t toInt(const char c) {
    return isDigit(c) ? c - '0' : c - 'A' + 10;
}

uint8_t toInt8Hex(const char *text) {
    return (toInt(text[0]) << 4) | toInt(text[1]);
}

uint16_t toInt16Hex(const char *text) {
    return ((uint16_t)toInt8Hex(text) << 8) | toInt8Hex(text + 2);
}

uint32_t toInt24Hex(const char *text) {
    return ((uint32_t)toInt16Hex(text) << 8) | toInt8Hex(text + 4);
}

uint32_t toInt32Hex(const char *text) {
    return ((uint32_t)toInt24Hex(text) << 8) | toInt8Hex(text + 6);
}

// Whether |pairs| hex byte pairs at |text| end the line and add up to |sum|.
// A line cut short or garbled on the way fails: its byte count would
// otherwise read past the line into what an earlier line left behind.
bool checkRecord(const char *text, int pairs, uint8_t sum) {
    if (strlen(text) != static_cast<size_t>(pairs) * 2)
        return false;
    uint8_t total = 0;
    for (int i = 0; i < pairs * 2; i++) {
        const auto c = text[i];
        if (!isDigit(c) && (c < 'A' || c > 'F'))
            return false;
        if (i % 2)
            total += toInt8Hex(text + i - 1);
    }
    return total == sum;
}

int badRecord() {
    cli.print("?bad record");
    return 0;
}

int loadIHexRecord(const char *line, uint32_t &addr) {
    const auto num = toInt8Hex(line + 1);
    const auto offset = toInt16Hex(line + 3);
    const auto type = toInt8Hex(line + 7);
    if ((type == 0 || type == 4) && !checkRecord(line + 1, num + 5, 0))
        return badRecord();
    if (type == 4) {
        // Extended linear address: the data field carries A31-A16.
        addr = static_cast<uint32_t>(toInt16Hex(line + 9)) << 16;
    } else if (type == 0) {
        addr &= ~UINT16_C(0xFFFF);
        addr |= offset;
        uint8_t buffer[64];
        for (int i = 0; i < num; i++) {
            buffer[i] = toInt8Hex(line + i * 2 + 9);
        }
        Debugger.target().loadCode(addr, buffer, num);
        const auto unit = Debugger.target().addressUnit();
        printAddr(addr / unit);
        cli.print(':');
        cli.printDec(num / unit, 2);
    }
    return num;
}

int loadS19Record(const char *line, uint32_t &addr) {
    // The count covers the address, the data and the checksum.
    const auto count = toInt8Hex(line + 2);
    const auto record = line + 2;
    int num;
    switch (line[1]) {
    case '1':
        addr = toInt16Hex(line + 4);
        num = count - 3;
        line += 8;
        break;
    case '2':
        addr = toInt24Hex(line + 4);
        num = count - 4;
        line += 10;
        break;
    case '3':
        addr = toInt32Hex(line + 4);
        num = count - 5;
        line += 12;
        break;
    default:
        return 0;
    }
    if (!checkRecord(record, count + 1, 0xFF))
        return badRecord();
    uint8_t buffer[64];
    for (int i = 0; i < num; i++) {
        buffer[i] = toInt8Hex(line + i * 2);
    }
    Debugger.target().loadCode(addr, buffer, num);
    const auto unit = Debugger.target().addressUnit();
    printAddr(addr / unit);
    cli.print(':');
    cli.printDec(num / unit, 2);
    return num;
}

#if defined(ENABLE_SDCARD)
// "sync" writes the cache's dirty blocks; "cache" shows it, and with
// "on", "off", "through" or "back" sets it first. False for other words.
bool handleCache(const char *word, const char *arg) {
    auto &cache = DiskImages::cache();
    auto ok = true;
    if (strcasecmp(word, "sync") == 0) {
        DiskImages::sync();
    } else if (strcasecmp(word, "cache") == 0) {
        if (strcasecmp(arg, "on") == 0) {
            cache.enable(true);
        } else if (strcasecmp(arg, "off") == 0) {
            ok = cache.enable(false);
        } else if (strcasecmp(arg, "through") == 0) {
            ok = cache.setPolicy(DiskCache::WRITE_THROUGH);
        } else if (strcasecmp(arg, "back") == 0) {
            cache.setPolicy(DiskCache::WRITE_BACK);
        } else if (*arg) {
            cli.print("?cache: ");
            cli.println(arg);
            return true;
        }
    } else {
        return false;
    }
    if (!ok)
        cli.println("?cache: dirty blocks not written, left as it was");
    DiskImages::printCache();
    return true;
}

// "drive file" mounts the file on that drive, "drive" alone unmounts it,
// and an empty line lists the drives and the cache. The disk prints each
// change.
void handleDisk(char *line, uintptr_t, State state) {
    if (state == State::CLI_CANCEL) {
        printPrompt();
        return;
    }
    cli.println();
    auto disk = Debugger.target().disk();
    if (disk == nullptr) {
        cli.println("?no disk");
        printPrompt();
        return;
    }
    if (*line) {
        auto path = line;
        while (*path && *path != ' ')
            ++path;
        const auto end = path;
        while (*path == ' ')
            ++path;
        *end = 0;
        SD.begin(BUILTIN_SDCARD);
        if (handleCache(line, path)) {
        } else if (*path == 0) {
            if (!disk->unmount(line)) {
                cli.print(line);
                cli.println(" not mounted");
            }
        } else {
            const auto mounted = disk->mount(line, path);
            if (mounted == Disk::MOUNT_NOT_FOUND) {
                cli.print(path);
                cli.println(" not found");
            } else if (mounted == Disk::MOUNT_NO_UNIT) {
                cli.print("?no drive ");
                cli.println(line);
            } else if (mounted == Disk::MOUNT_BAD_SIZE) {
                cli.print(path);
                cli.println(": no disk format of its size");
            }
        }
    } else {
        disk->printDrives();
        DiskImages::printCache();
    }
    printPrompt();
}

void handleLoadFile(char *line, uintptr_t, State state) {
    if (state == State::CLI_CANCEL) {
        printPrompt();
        return;
    }
    cli.println();
    if (*line) {
        SD.begin(BUILTIN_SDCARD);
        File file = SD.open(line);
        if (!file) {
            cli.print(line);
            cli.println(" not found");
        } else {
            uint32_t size = 0;
            char buffer[80];
            char *p = buffer;
            uint32_t addr = 0;
            // Each data record prints its address and size only, as many
            // to a line as fit in 80 columns.
            const auto &target = Debugger.target();
            const auto digits = Debugger::numDigits(
                    target.addressWidth(), target.inputRadix());
            const auto perLine = 80 / (digits + 4);  // "ADDR:SS "
            auto column = 0;
            while (file.available() > 0) {
                const char c = file.read();
                if (c == '\n') {
                    *p = 0;
                    const auto data =
                            (*buffer == 'S' && buffer[1] >= '1' &&
                                    buffer[1] <= '3') ||
                            (*buffer == ':' && toInt8Hex(buffer + 7) == 0);
                    if (data && column)
                        cli.print(' ');
                    if (*buffer == 'S') {
                        size += loadS19Record(buffer, addr);
                    } else if (*buffer == ':') {
                        size += loadIHexRecord(buffer, addr);
                    }
                    if (data && ++column == perLine) {
                        cli.println();
                        column = 0;
                    }
                    p = buffer;
                } else if (c != '\r' && p < buffer + sizeof(buffer) - 1) {
                    *p++ = c;
                }
            }
            file.close();
            if (column)
                cli.println();
            cli.println();
            cli.print(size);
            cli.println(" bytes loaded");
            Debugger.target().fileLoaded(line);
        }
    }
    printPrompt();
}
#endif

#if defined(ENABLE_SDCARD)
// 'Y': a card file to or from the host by YMODEM over the console, which
// a terminal's own transfer menu or lrzsz drives; the CPU stays halted.
struct ConsoleLink : YmodemLink {
    int get(uint32_t ms) override {
        const auto start = millis();
        while (!Console.available()) {
            Watchdog::feed();
            Debugger.target().idle();
            if (millis() - start >= ms)
                return -1;
        }
        return Console.read();
    }
    void put(const uint8_t *data, size_t len) override {
        Console.write(data, len);
        Console.flush();
    }
    // Eats what the other end sends after the session, so none of it
    // reaches the prompt as a command, and outlasts lrzsz's exit, which
    // flushes its input: a report printed sooner would go with it.
    void drain() {
        while (get(500) >= 0)
            ;
    }
} console_link;

// Up to |limit| bytes of a card file from |at|; a received file goes to
// |at|, named by the sender when the command gave no path.
struct TransferFile : YmodemSink, YmodemSource {
    CardFile file;
    uint32_t at;
    uint32_t limit;
    bool named;  // by the command, not the sender

    bool open(const char *name, uint32_t) override {
        if (named)
            return true;
        // The sender's name, less any directory, lands in the card's root.
        const auto slash = strrchr(name, '/');
        return file.open(slash ? slash + 1 : name, true);
    }
    bool write(const uint8_t *data, uint16_t len) override {
        if (!file.write(at, data, len))
            return false;
        at += len;
        return true;
    }
    uint16_t read(uint8_t *data, uint16_t len) override {
        if (len > limit)
            len = limit;
        const auto got = file.read(at, data, len);
        at += got;
        limit -= got;
        return got;
    }
} transfer;

char ymodem_line[80];

// The next word of |p|, ended in place; empty at the line's end.
char *nextWord(char *&p) {
    while (*p == ' ')
        ++p;
    const auto word = p;
    while (*p && *p != ' ')
        ++p;
    if (*p)
        *p++ = 0;
    return word;
}

// The hexadecimal |word| into |value|, |defval| for an empty one; false
// for anything else.
bool hexWord(const char *word, uint32_t &value, uint32_t defval) {
    value = defval;
    if (*word == 0)
        return true;
    char *end;
    value = strtoul(word, &end, 16);
    return *end == 0;
}

// The CRC-32 of zlib and PNG, continued from |crc|.
uint32_t crc32(uint32_t crc, const uint8_t *data, uint16_t len) {
    static constexpr uint32_t TABLE[16] = {
            0x00000000, 0x1DB71064, 0x3B6E20C8, 0x26D930AC, 0x76DC4190, 0x6B6B51F4,
            0x4DB26158, 0x5005713C, 0xEDB88320, 0xF00F9344, 0xD6D6A3E8, 0xCB61B38C,
            0x9B64C2B0, 0x86D3D2D4, 0xA00AE278, 0xBDBDF21C,
    };
    crc = ~crc;
    while (len--) {
        crc ^= *data++;
        crc = TABLE[crc & 15] ^ (crc >> 4);
        crc = TABLE[crc & 15] ^ (crc >> 4);
    }
    return ~crc;
}

// The file's size, then the CRC-32 of each |chunk| bytes, eight a line
// after the offset of the first; ^C stops it.
void printCrcs(uint32_t chunk) {
    const auto size = transfer.file.size();
    cli.print(size);
    cli.println(" bytes");
    for (uint32_t at = 0, column = 0; at < size; at += chunk) {
        uint32_t crc = 0;
        for (uint32_t done = 0; done < chunk;) {
            uint8_t data[512];
            const auto left = chunk - done;
            const auto num = transfer.file.read(
                    at + done, data, left < sizeof(data) ? left : sizeof(data));
            if (num == 0)
                break;
            crc = crc32(crc, data, num);
            done += num;
            Watchdog::feed();
            if (Console.available() && Console.read() == 0x03) {
                cli.println();
                return;
            }
        }
        if (column == 0) {
            cli.printHex(at, 8);
            cli.print(':');
        }
        cli.print(' ');
        cli.printHex(crc, 8);
        if (++column == 8 || at + chunk >= size) {
            cli.println();
            column = 0;
        }
    }
}

void handleYmodem(char *line, uintptr_t, State state) {
    if (state == State::CLI_CANCEL) {
        printPrompt();
        return;
    }
    cli.println();
    const auto verb = nextWord(line);
    const auto path = nextWord(line);
    const auto put = strcmp(verb, "put") == 0;
    const auto get = strcmp(verb, "get") == 0;
    const auto crc = strcmp(verb, "crc") == 0;
    const auto rm = strcmp(verb, "rm") == 0;
    const auto first = nextWord(line);
    const auto second = nextWord(line);
    uint32_t offset, length;
    if (!(put || get || crc || rm) || (*path == 0 && !put) || (rm && *first) ||
            !hexWord(first, offset, crc ? 0x1000 : 0) ||
            !hexWord(second, length, UINT32_MAX) || (crc && offset < 0x200)) {
        cli.println("?put [file [offset [size]]], get file [offset [len]], "
                    "crc file [chunk] or rm file");
        printPrompt();
        return;
    }
    SD.begin(BUILTIN_SDCARD);
    if (rm) {
        const auto removed = CardFile::remove(path);
        cli.print(path);
        cli.println(removed == CardFile::REMOVED  ? " removed"
                    : removed == CardFile::IN_USE ? ": in use, not removed"
                                                  : " not found");
        printPrompt();
        return;
    }
    transfer.named = *path != 0;
    if (transfer.named && !transfer.file.open(path, put)) {
        cli.print(path);
        cli.println(put ? ": can't open" : " not found");
        printPrompt();
        return;
    }
    transfer.at = offset;
    if (crc) {
        printCrcs(offset);
    } else {
        Ymodem ymodem(console_link);
        Ymodem::Result result;
        uint32_t count;
        if (put) {
            cli.println("YMODEM: send the file now (^C cancels)");
            result = ymodem.receive(transfer, count);
            if (result == Ymodem::OK) {
                // Without an offset the file is replaced, so it ends where
                // the received data does; a size given cuts it there.
                if (*second)
                    transfer.file.truncate(length);
                else if (*first == 0)
                    transfer.file.truncate(count);
            }
            transfer.file.flush();
        } else {
            const auto size = transfer.file.size();
            count = offset < size ? size - offset : 0;
            if (count > length)
                count = length;
            transfer.limit = count;
            const auto slash = strrchr(path, '/');
            cli.println("YMODEM: receive the file now (^C cancels)");
            result = ymodem.send(slash ? slash + 1 : path, count, transfer);
        }
        console_link.drain();
        cli.println();
        cli.print("YMODEM ");
        cli.print(Ymodem::name(result));
        if (result == Ymodem::OK) {
            cli.print(": ");
            cli.print(count);
            cli.print(put ? " bytes written" : " bytes read");
        }
        cli.println();
    }
    transfer.file.close();
    printPrompt();
}
#endif

struct UploadContext {
    uint32_t size;
    uint32_t addr;
    char buffer[80];
    uintptr_t extra() { return reinterpret_cast<uintptr_t>(this); }
    static UploadContext *context(uintptr_t extra) {
        return reinterpret_cast<UploadContext *>(extra);
    }
} upload_context;

void handleUploadFile(char *line, uintptr_t extra, State state) {
    UploadContext *context = UploadContext::context(extra);
    if (state == State::CLI_CANCEL) {
        cli.print(context->size);
        cli.println(" bytes uploaded");
        printPrompt();
        return;
    }
    const auto c = context->buffer[0];
    if (c == 'S') {
        context->size += loadS19Record(context->buffer, context->addr);
        cli.println();
    } else if (c == ':') {
        context->size += loadIHexRecord(context->buffer, context->addr);
        cli.println();
    } else if (c) {
        // A record that lost its mark on the way.
        badRecord();
        cli.println();
    }
    cli.readLine(handleUploadFile, context->extra(), context->buffer,
            sizeof(context->buffer));
}

void handleRegisterValue(uint32_t, uintptr_t, State);

void handleSetRegister(char *word, uintptr_t extra, State state) {
    if (state == State::CLI_DELETE)
        return;
    uint8_t reg;
    uint32_t max;
    const auto radix = Debugger.target().inputRadix();
    if ((reg = Debugger.target().validRegister(word, max)) != 0) {
        cli.print('?');
        cli.readNum(handleRegisterValue, reg, radix, max);
        return;
    }
    Debugger.target().helpRegisters();
    printPrompt();
}

void handleRegisterValue(uint32_t value, uintptr_t reg, State state) {
    if (state == State::CLI_DELETE) {
        cli.backspace(2);  // ' ', '?'
        cli.readWord(
                handleSetRegister, 0, str_buffer, sizeof(str_buffer), true);
        return;
    }
    if (state != State::CLI_CANCEL) {
        const auto dis = Debugger.target().setRegister(reg, value);
        cli.println();
        Debugger.target().printRegisters(dis);
    }
    printPrompt();
}

void handleIo(char *, uintptr_t, State);
void handleIoBase(uint32_t, uintptr_t, State);
void handleIoRx(uint32_t, uintptr_t, State);

uint32_t io_base;
uint32_t io_rx;

void handleIoTx(uint32_t val, uintptr_t extra, State state) {
    if (state != State::CLI_CANCEL) {
        auto &dev = *reinterpret_cast<Device *>(extra);
        if (state == State::CLI_DELETE) {
            cli.backspace();
            cli.readNum(handleIoRx, extra, Debugger.target().inputRadix(),
                    UINT8_MAX, io_rx);
            return;
        }
        dev.setBaseAddr(io_base);
        dev.setVector(io_rx, val);
        cli.println();
        Debugger.target().printDevices();
    }
    printPrompt();
}

void handleIoRx(uint32_t val, uintptr_t extra, State state) {
    if (state != State::CLI_CANCEL) {
        auto &dev = *reinterpret_cast<Device *>(extra);
        if (state == State::CLI_DELETE) {
            cli.backspace();
            cli.readNum(handleIoBase, extra, Debugger.target().inputRadix(),
                    UINT32_MAX, io_base);
            return;
        }
        if (state == State::CLI_SPACE) {
            io_rx = val;
            cli.readNum(handleIoTx, extra, Debugger.target().inputRadix(),
                    UINT8_MAX);
            return;
        }
        dev.setBaseAddr(io_base);
        dev.setVector(val, val);
        cli.println();
        Debugger.target().printDevices();
    }
    printPrompt();
}

void handleIoBase(uint32_t val, uintptr_t extra, State state) {
    if (state != State::CLI_CANCEL) {
        auto &dev = *reinterpret_cast<Device *>(extra);
        if (state == State::CLI_DELETE) {
            cli.backspace();
            strcpy(str_buffer, dev.name());
            cli.readWord(handleIo, 0, str_buffer, sizeof(str_buffer), true);
            return;
        }
        if (state == State::CLI_SPACE) {
            io_base = val;
            cli.readNum(handleIoRx, extra, Debugger.target().inputRadix(),
                    UINT8_MAX);
            return;
        }
        dev.setBaseAddr(val);
        cli.println();
        Debugger.target().printDevices();
    }
    printPrompt();
}

void handleIo(char *line, uintptr_t extra, State state) {
    if (state != State::CLI_CANCEL) {
        const auto nulldev = Devs::nullDevice();
        const auto off = line[0] == '-';
        auto dev = Debugger.target().parseDevice(off ? line + 1 : line);
        if (state == State::CLI_SPACE && !off) {
            if (dev != nulldev) {
                // A base of any width, so the listing's digits read back.
                const auto radix = Debugger.target().inputRadix();
                cli.readNum(handleIoBase, reinterpret_cast<uintptr_t>(dev),
                        radix, UINT32_MAX);
                return;
            }
        }
        cli.println();
        if (dev != nulldev) {
            if (off) {
                Debugger.target().disableDevice(dev);
            } else {
                Debugger.target().enableDevice(dev);
            }
            Debugger.target().printDevices();
        }
    }
    printPrompt();
}

void handleProtectArea(uint32_t value, uintptr_t extra, State state) {
    const auto maxAddr = Debugger.target().maxAddr();
    const auto radix = Debugger.target().inputRadix();
    if (state == State::CLI_DELETE) {
        if (extra == PROG_END) {
            cli.backspace();
            cli.readNum(
                    handleProtectArea, PROG_ADDR, radix, maxAddr, last_addr);
        }
        return;
    }
    if (state != State::CLI_CANCEL) {
        if (state == State::CLI_SPACE && extra == PROG_ADDR) {
            last_addr = value;
            cli.readNum(handleProtectArea, PROG_END, radix, maxAddr);
            return;
        }
        if (extra == PROG_END)
            Debugger.target().setProtectArea(last_addr, value);
        cli.println();
        Debugger.target().printProtectArea();
    }
    printPrompt();
}

void handleSetBreak(uint32_t value, uintptr_t extra, State state) {
    if (state != State::CLI_CANCEL) {
        if (Debugger.breakPoints().set(value)) {
            cli.println("set");
        } else {
            cli.println("full");
        }
        Debugger.breakPoints().print();
    }
    printPrompt();
}

void handleClearBreak(char *line, uintptr_t extra, State state) {
    if (state != State::CLI_CANCEL) {
        const auto index = atoi(str_buffer);
        if (Debugger.breakPoints().clear(index)) {
            cli.println(" cleared");
            Debugger.breakPoints().print();
        } else {
            cli.println();
        }
    }
    printPrompt();
}

void handleWriteIdentity(char *line, uintptr_t extra, State state) {
    if (state != State::CLI_CANCEL) {
        cli.println();
        if (line[0] == '+')
            Identity::writeIdentity(line + 1);
    }
    printPrompt();
}

// |us|, comma-grouped every 3 digits (5108726 -> "5,108,726").
void printCommaDec(uint32_t us) {
    if (us >= 1000) {
        printCommaDec(us / 1000);
        cli.print(',');
        const auto rem = us % 1000;
        if (rem < 100)
            cli.print('0');
        if (rem < 10)
            cli.print('0');
        cli.print(rem);
    } else {
        cli.print(us);
    }
}

// How long a G/g actually ran the target, to microsecond precision --
// Pins::retrieveRunMicros() already excludes the debugger's own
// save/restore and any post-run disassembly.
void printElapsed(uint32_t us) {
    cli.print("Elapsed ");
    printCommaDec(us);
    cli.println(" usec");
}

}  // namespace

void Debugger::go(uint32_t lines) {
    if (_breakPoints.on(target().nextIp())) {
        // step over break point; returning before run() must drop a
        // go-until's temporary break point itself
        if (!target().step(false)) {
            _breakPoints.clearTemp();
            return;
        }
        // Stop at consecutive break point
        if (_breakPoints.on(target().nextIp())) {
            _breakPoints.clearTemp();
            target().printRegisters();
            return;
        }
    }
    target().setRunLineLimit(lines);
    target().run();
    target().printRegisters();
    const auto us = target().retrieveRunMicros();
    if (us)
        printElapsed(us);
}

void Debugger::exec(char c) {
    const auto maxData = target().maxData();
    const auto maxAddr = target().maxAddr();
    const auto radix = target().inputRadix();
    switch (c) {
    case 'R':
        cli.println("Reset");
        target().reset();
        if (_verbose)
            target().printCycles();
        target().printRegisters();
        break;
    case 'd':
        cli.print("Data dump? ");
        cli.readNum(handleDump, DATA_ADDR, radix, maxData);
        return;
    case 'p':
        cli.print("Program dump? ");
        cli.readNum(handleDump, PROG_ADDR, radix, maxAddr);
        return;
#ifdef WITH_DISASSEMBLER
    case 'D':
        cli.print("Disassemble? ");
        cli.readNum(handleDisassemble, PROG_ADDR, radix, maxAddr);
        return;
#endif
#ifdef WITH_ASSEMBLER
    case 'A':
        cli.print("Assemble? ");
        cli.readNum(handleAssembler, 0, radix, maxAddr);
        return;
#endif
    case 'm':
        cli.print("Data Memory? ");
        cli.readNum(handleMemory, DATA_ADDR, radix, maxData);
        return;
    case 'M':
        cli.print("Program Memory? ");
        cli.readNum(handleMemory, PROG_ADDR, radix, maxAddr);
        return;
    case 'c':
    case 'C':
        fill_prog = (c == 'C');
        cli.print(fill_prog ? "Fill Program? " : "Fill Data? ");
        cli.readNum(handleFill, FILL_ADDR, radix, fill_prog ? maxAddr : maxData);
        return;
    case 'P':
        if (target().printProtectArea()) {
            cli.print("  Area? ");
            cli.readNum(handleProtectArea, PROG_ADDR, radix, maxAddr);
            return;
        } else {
            cli.println("No area");
        }
        break;
    case 'B':
        cli.print("Break addr? ");
        cli.readNum(handleSetBreak, 0, radix, maxAddr);
        return;
    case 'b':
        cli.println("Break points");
        if (breakPoints().print()) {
            cli.print("clear? ");
            cli.readLine(handleClearBreak, 0, str_buffer, sizeof(str_buffer));
            return;
        }
        break;
    case 'r':
        cli.println("Registers");
        target().printAllRegisters();
        break;
    case '=':
        cli.print("Set register? ");
        cli.readWord(handleSetRegister, 0, str_buffer, sizeof(str_buffer));
        return;
    case 'S':
        cli.println("Step");
        if (_verbose) {
            target().step(false);
            target().printCycles();
        } else {
            target().step(true);
        }
        target().printRegisters();
        break;
    case 'G':
        cli.print("Go, backtrace? ");
        cli.readDec(handleGo, 0, UINT32_MAX);
        return;
    case 'g':
        cli.print("Go until? ");
        cli.readNum(handleGoUntil, 0, radix, maxAddr);
        return;
#if defined(ENABLE_SDCARD)
    case 'F':
        cli.print("Files? ");
        cli.readLine(handleFileListing, 0, str_buffer, sizeof(str_buffer));
        return;
    case 'L':
        cli.print("Load? ");
        cli.readLine(handleLoadFile, 0, str_buffer, sizeof(str_buffer));
        return;
    case 'O':
        cli.print("Disk? ");
        cli.readLine(handleDisk, 0, str_buffer, sizeof(str_buffer));
        return;
    case 'Y':
        cli.print("YMODEM? ");
        cli.readLine(handleYmodem, 0, ymodem_line, sizeof(ymodem_line));
        return;
#endif
    case 'U':
        cli.println("Upload waiting...");
        upload_context.size = 0;
        // An extended address record only lasts for its own file.
        upload_context.addr = 0;
        cli.readLine(handleUploadFile, upload_context.extra(),
                upload_context.buffer, sizeof(upload_context.buffer));
        return;
    case 'I':
        cli.println("I/O Devices");
        target().printDevices();
        cli.print("which? ");
        cli.readWord(handleIo, 0, str_buffer, sizeof(str_buffer));
        return;
    case 'W':
        cli.print("Write identity? ");
        cli.readLine(handleWriteIdentity, 0, str_buffer, sizeof(str_buffer));
        return;
    case 'V':
        _verbose = !_verbose;
        cli.print("Verbose ");
        cli.println(_verbose ? "ON" : "OFF");
        break;
#ifdef TUNE_CLOCK
    case 'K':
        cli.print("Clock input kHz? ");
        cli.readDec(handleClockInput, 0, UINT32_MAX / 1000);
        return;
#endif
#ifdef STRESS_HALTGO
    case 'y':
        cli.print("Yield interval? ");
        cli.readDec(handleYield, 0, UINT32_MAX);
        return;
#endif
    case '?':
        help();
        break;
#ifdef PROFILE_CYCLES
    case 'X':
        // Tests the watchdog: hang without feeding it, telling how long
        // from the cycle counter, which wraps after 7 s at 600 MHz.
        cli.println("Hang until the watchdog reboots");
        for (uint32_t start = ARM_DWT_CYCCNT, next = 0;;) {
            const uint32_t ns = uint64_t(ARM_DWT_CYCCNT - start) * 1000 /
                                (F_CPU_ACTUAL / 1000000);
            if (ns >= next) {
                cli.print("hung ");
                cli.printDec(ns);
                cli.println(" ns");
                Console.flush();
                next += 500000000;
            }
        }
#endif
    case '\r':
        cli.println();
    case '\n':
        break;
    default:
        return;
    }
    printPrompt();
}

void Debugger::begin(Target *target) {
    _target = target;
    target->begin();
    banner();
    target->printRegisters();
    cli.println("? for help");
    printPrompt();
}

void Debugger::loop() {
    cli.loop();
    target().idle();
}

}  // namespace debugger

// Local Variables:
// mode: c++
// c-basic-offset: 4
// tab-width: 4
// End:
// vim: set ft=cpp et ts=4 sw=4:
