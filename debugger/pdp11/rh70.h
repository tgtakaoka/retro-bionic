#ifndef __RH70_H__
#define __RH70_H__

#include <stdint.h>

namespace debugger {
namespace pdp11 {

/**
 * What an RH70 works on: its drives' packs and the memory it moves them
 * to and from.
 */
struct Rh70Host {
    virtual ~Rh70Host() {}
    // Whether |drive| holds a pack.
    virtual bool online(uint8_t drive) const = 0;
    // Moves |bytes| between |drive|'s blocks from |lbn| and memory at
    // |addr|; a write's last block is padded with zeros. False when the
    // pack fails.
    virtual bool transfer(uint8_t drive, uint32_t lbn, uint32_t addr,
            uint32_t bytes, bool toDisk) = 0;
};

/**
 * An RH70 Massbus controller with RP06 drives (RH70 Massbus Controller
 * Technical Manual, RP04/05/06 Device Control Logic Maintenance Manual):
 * the controller's CS1, WC, BA, CS2, DB, BAE and CS3 and each drive's
 * DA, DS, ER1, AS, LA, MR, DT, SN, OF, DC, CC and the rest, 22 words.
 * BA and BAE address 22 bits. A transfer is done whole within the write
 * that starts it, and service() sets DONE after; a seek or search ends
 * with its attention on the next service(). The interrupt is requested
 * as DONE comes with IE, or while IE, DONE and an attention or a
 * transfer error stand together; its acknowledge clears IE.
 */
struct Rh70 {
    // Drives 0 and 1, which V7's hp.c looks for; the others are absent.
    static constexpr uint8_t DRIVES = 2;
    static constexpr uint16_t CYLINDERS = 815;
    static constexpr uint8_t TRACKS = 19;
    static constexpr uint8_t SECTORS = 22;
    static constexpr uint32_t BLOCKS = uint32_t(CYLINDERS) * TRACKS * SECTORS;
    // The register's offsets.
    static constexpr uint8_t CS1 = 000;
    static constexpr uint8_t WC = 002;
    static constexpr uint8_t BA = 004;
    static constexpr uint8_t DA = 006;
    static constexpr uint8_t CS2 = 010;
    static constexpr uint8_t DS = 012;
    static constexpr uint8_t ER1 = 014;
    static constexpr uint8_t AS = 016;
    static constexpr uint8_t LA = 020;
    static constexpr uint8_t DB = 022;
    static constexpr uint8_t MR = 024;
    static constexpr uint8_t DT = 026;
    static constexpr uint8_t SN = 030;
    static constexpr uint8_t OF = 032;
    static constexpr uint8_t DC = 034;
    static constexpr uint8_t CC = 036;
    static constexpr uint8_t ER2 = 040;
    static constexpr uint8_t ER3 = 042;
    static constexpr uint8_t EC1 = 044;
    static constexpr uint8_t EC2 = 046;
    static constexpr uint8_t BAE = 050;
    static constexpr uint8_t CS3 = 052;
    static constexpr uint8_t SIZE = 054;

    Rh70(Rh70Host &host) : _host(host) {}

    // A bus reset or CS2's controller clear.
    void reset();
    // A read of the register at |offset|; a drive's register of an
    // absent drive reads 0 and sets CS2's NED.
    uint16_t read(uint8_t offset);
    // What read() would return, without its side effects.
    uint16_t peek(uint8_t offset) const;
    void write(uint8_t offset, uint16_t data);
    // A byte write; an odd |offset| is the register's high byte.
    void writeByte(uint8_t offset, uint8_t data);
    // Ends what a register access started; true when it did something.
    bool service();
    bool requesting() const;
    // The CPU took the interrupt.
    void acknowledge();

private:
    struct Drive {
        uint16_t function = 0;  // CS1's function and GO, last written
        uint16_t da = 0;
        uint16_t er1 = 0;
        uint16_t mr = 0;
        uint16_t of = 0;
        uint16_t dc = 0;
        uint16_t cc = 0;
        bool vv = false;   // volume valid
        bool ata = false;  // attention
        bool seeking = false;  // the attention comes on the next service
    };

    Rh70Host &_host;
    Drive _drives[DRIVES];
    uint16_t _cs1 = 0;  // IE, DONE and TRE
    uint16_t _wc = 0;
    uint16_t _ba = 0;
    uint16_t _cs2 = 0;
    uint16_t _db = 0;
    uint16_t _bae = 0;  // address bits 21-16; CS1 shows 17 and 16
    bool _iff = false;  // DONE came with IE: the interrupt is requested
    bool _done = false;  // a transfer ended; DONE comes on the next service
    uint8_t _sector = 0;  // the sector LA shows, as the pack turns

    uint8_t drive() const { return _cs2 & 7; }
    uint16_t status(uint8_t drive) const;
    uint16_t attentions() const;
    void writeCs1(uint16_t data, bool low, bool high);
    void writeCs2(uint16_t data);
    void writeDrive(uint8_t offset, uint16_t data);
    void go(uint8_t drive);
    void transfer(Drive &d, bool toDisk);
    void setDone();
};

}  // namespace pdp11
}  // namespace debugger
#endif /* __RH70_H__ */

// Local Variables:
// mode: c++
// c-basic-offset: 4
// tab-width: 4
// End:
// vim: set ft=cpp et ts=4 sw=4:
