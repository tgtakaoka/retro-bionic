// Host-side tests for the RH70 and its RP06 drives, against a memory and
// packs in arrays: `pio test -e native -f test_rh70`. The sequences are
// V7's: hpuboot, /boot's hp.c and the kernel's hp.c
// (debugger/pdp11/rh70.cpp).

#include <unity.h>

#include <vector>

#include "pdp11/rh70.h"

using namespace debugger::pdp11;

namespace {

constexpr uint32_t MEM_WORDS = 1 << 21;  // the 22-bit space
constexpr uint32_t BLOCK = 512;
constexpr uint32_t PACK = Rh70::BLOCKS * BLOCK;

// CS1
constexpr uint16_t GO = 01;
constexpr uint16_t SEARCH = 030;
constexpr uint16_t PRESET = 020;
constexpr uint16_t DCLR = 010;
constexpr uint16_t WCOM = 060;
constexpr uint16_t RCOM = 070;
constexpr uint16_t IE = 0100;
constexpr uint16_t DONE = 0200;
constexpr uint16_t TRE = 040000;
constexpr uint16_t SC = 0100000;
// CS2
constexpr uint16_t CLR = 040;
constexpr uint16_t NEM = 04000;
constexpr uint16_t NED = 010000;
// DS
constexpr uint16_t VV = 0100;
constexpr uint16_t DRY = 0200;
constexpr uint16_t DPR = 0400;
constexpr uint16_t MOL = 010000;
constexpr uint16_t ERR = 040000;
constexpr uint16_t ATA = 0100000;
// ER1
constexpr uint16_t UNS = 040000;
constexpr uint16_t FMT22 = 010000;

struct FakeHost final : Rh70Host {
    std::vector<uint16_t> mem;
    std::vector<uint8_t> pack[Rh70::DRIVES];

    FakeHost() : mem(MEM_WORDS, 0) {}

    bool online(uint8_t drive) const override { return !pack[drive].empty(); }
    bool transfer(uint8_t drive, uint32_t lbn, uint32_t addr, uint32_t bytes,
            bool toDisk) override {
        auto &d = pack[drive];
        const uint32_t end = (bytes + BLOCK - 1) / BLOCK * BLOCK;
        for (uint32_t i = 0; i < end; i += 2) {
            const auto at = lbn * BLOCK + i;
            if (toDisk) {
                const uint16_t w = i < bytes ? mem[(addr + i) / 2] : 0;
                d[at] = w;
                d[at + 1] = w >> 8;
            } else if (i < bytes) {
                mem[(addr + i) / 2] = d[at] | (d[at + 1] << 8);
            }
        }
        return true;
    }
};

FakeHost *host;
Rh70 *rh;

// Each pack byte: its block number and offset.
uint8_t packByte(uint32_t at) {
    return (at / BLOCK) ^ (at & 0xFF);
}

uint16_t packWord(uint32_t lbn, uint32_t word) {
    const auto at = lbn * BLOCK + 2 * word;
    return packByte(at) | (packByte(at + 1) << 8);
}

uint32_t lbnOf(uint16_t cyl, uint8_t track, uint8_t sector) {
    return (uint32_t(cyl) * Rh70::TRACKS + track) * Rh70::SECTORS + sector;
}

void serviceAll() {
    while (rh->service())
        ;
}

// hpuboot: drive 0, a preset, FMT22, then block 0 to 0 by word writes,
// waiting on DONE with no interrupt.
void test_boot_block() {
    rh->write(Rh70::CS2, 0);
    rh->write(Rh70::CS1, PRESET | GO);
    rh->write(Rh70::OF, FMT22);
    TEST_ASSERT_EQUAL_HEX16(VV | DRY | DPR | MOL, rh->read(Rh70::DS));
    rh->write(Rh70::DC, 0);
    rh->write(Rh70::DA, 0);
    rh->write(Rh70::BA, 0);
    rh->write(Rh70::WC, uint16_t(-256));
    rh->write(Rh70::CS1, RCOM | GO);
    TEST_ASSERT_EQUAL_HEX16(0, rh->read(Rh70::CS1) & DONE);
    serviceAll();
    TEST_ASSERT_EQUAL_HEX16(DONE, rh->read(Rh70::CS1) & (DONE | TRE | SC));
    TEST_ASSERT_FALSE(rh->requesting());
    for (auto i = 0; i < 256; ++i)
        TEST_ASSERT_EQUAL_HEX16(packWord(0, i), host->mem[i]);
    TEST_ASSERT_EQUAL_HEX16(0, rh->read(Rh70::WC));
    TEST_ASSERT_EQUAL_HEX16(BLOCK, rh->read(Rh70::BA));
    TEST_ASSERT_EQUAL_HEX16(1, rh->read(Rh70::DA));
}

// The kernel's hpustart sets IE by a byte write while DONE stands: no
// interrupt. A search ends with an attention, which interrupts while IE;
// the acknowledge clears IE, and writing AS clears the attention.
void test_search_attention() {
    rh->write(Rh70::CS2, 0);
    rh->writeByte(Rh70::CS1, IE);
    rh->write(Rh70::AS, 1);
    TEST_ASSERT_FALSE(rh->requesting());
    rh->writeByte(Rh70::CS1, IE | PRESET | GO);
    rh->write(Rh70::OF, FMT22);
    rh->write(Rh70::DC, 100);
    rh->write(Rh70::DA, 5);
    rh->writeByte(Rh70::CS1, IE | SEARCH | GO);
    TEST_ASSERT_FALSE(rh->requesting());
    serviceAll();
    TEST_ASSERT_TRUE(rh->requesting());
    TEST_ASSERT_EQUAL_HEX16(SC | DONE | IE, rh->read(Rh70::CS1) & (SC | DONE | IE));
    TEST_ASSERT_EQUAL_HEX16(ATA, rh->read(Rh70::DS) & ATA);
    TEST_ASSERT_EQUAL(100, rh->read(Rh70::CC));
    rh->acknowledge();
    TEST_ASSERT_FALSE(rh->requesting());
    TEST_ASSERT_EQUAL_HEX16(1, rh->read(Rh70::AS));
    // hpintr's hpustart: IE again with the attention up requests, until
    // AS is written.
    rh->writeByte(Rh70::CS1, IE);
    TEST_ASSERT_TRUE(rh->requesting());
    rh->write(Rh70::AS, 1);
    TEST_ASSERT_FALSE(rh->requesting());
    TEST_ASSERT_EQUAL_HEX16(0, rh->read(Rh70::CS1) & SC);
}

// hpstart: a read with IE to 22-bit memory, BAE the bits 21-16 and CS1
// bits 17-16 too, as the kernel writes it. DONE interrupts once.
void test_read_22bit() {
    const uint32_t addr = 03456000;
    rh->write(Rh70::CS2, 0);
    rh->write(Rh70::DC, 3);
    rh->write(Rh70::DA, (2 << 8) | 21);  // the track's last sector
    rh->write(Rh70::BA, addr & 0177777);
    rh->write(Rh70::BAE, addr >> 16);
    rh->write(Rh70::WC, uint16_t(-512));  // two blocks
    rh->write(Rh70::CS1, (((addr >> 16) & 3) << 8) | IE | RCOM | GO);
    serviceAll();
    TEST_ASSERT_TRUE(rh->requesting());
    rh->acknowledge();
    TEST_ASSERT_FALSE(rh->requesting());
    serviceAll();
    TEST_ASSERT_FALSE(rh->requesting());
    const auto lbn = lbnOf(3, 2, 21);
    for (auto i = 0; i < 512; ++i)
        TEST_ASSERT_EQUAL_HEX16(packWord(lbn + i / 256, i % 256),
                host->mem[addr / 2 + i]);
    TEST_ASSERT_EQUAL_HEX16(0, host->mem[addr / 2 - 1]);
    TEST_ASSERT_EQUAL_HEX16(0, host->mem[addr / 2 + 512]);
    const uint32_t end = addr + 2 * BLOCK;
    TEST_ASSERT_EQUAL_HEX16(end & 0177777, rh->read(Rh70::BA));
    TEST_ASSERT_EQUAL_HEX16(end >> 16, rh->read(Rh70::BAE));
    TEST_ASSERT_EQUAL_HEX16((end >> 8) & 01400, rh->read(Rh70::CS1) & 01400);
    // Past the track's end: the next track's sector 1.
    TEST_ASSERT_EQUAL_HEX16((3 << 8) | 1, rh->read(Rh70::DA));
    TEST_ASSERT_EQUAL(3, rh->read(Rh70::DC));
    TEST_ASSERT_EQUAL(3, rh->read(Rh70::CC));
}

// /boot's hp.c writes A17-16 in CS1 only, BAE left as a reset made it.
void test_cs1_address_bits() {
    rh->write(Rh70::CS2, 0);
    rh->write(Rh70::DC, 0);
    rh->write(Rh70::DA, 0);
    rh->write(Rh70::BA, 0100000);
    rh->write(Rh70::WC, uint16_t(-256));
    rh->write(Rh70::CS1, (2 << 8) | RCOM | GO);
    serviceAll();
    TEST_ASSERT_EQUAL_HEX16(packWord(0, 0), host->mem[0500000 / 2]);
    TEST_ASSERT_EQUAL_HEX16(2, rh->read(Rh70::BAE));
}

// A write pads its last block with zeros and crosses a cylinder.
void test_write_partial() {
    rh->write(Rh70::CS2, 0);
    for (auto i = 0; i < 300; ++i)
        host->mem[01000 / 2 + i] = 0xA000 + i;
    rh->write(Rh70::DC, 10);
    rh->write(Rh70::DA, (18 << 8) | 21);  // the cylinder's last block
    rh->write(Rh70::BA, 01000);
    rh->write(Rh70::WC, uint16_t(-300));
    rh->write(Rh70::CS1, WCOM | GO);
    serviceAll();
    const auto lbn = lbnOf(10, 18, 21);
    for (auto i = 0; i < 512; ++i) {
        const uint16_t w = host->pack[0][(lbn * BLOCK) + 2 * i] |
                           (host->pack[0][(lbn * BLOCK) + 2 * i + 1] << 8);
        TEST_ASSERT_EQUAL_HEX16(i < 300 ? 0xA000 + i : 0, w);
    }
    TEST_ASSERT_EQUAL_HEX16(1, rh->read(Rh70::DA));  // cylinder 11 sector 1
    TEST_ASSERT_EQUAL(11, rh->read(Rh70::DC));
}

// A read past the I/O page's start stops there with NEM; TRE comes and
// a write of TRE to CS1's high byte clears it.
void test_nem_and_tre() {
    rh->write(Rh70::CS2, 0);
    rh->writeByte(Rh70::CS1, IE);
    rh->write(Rh70::DC, 0);
    rh->write(Rh70::DA, 0);
    rh->write(Rh70::BA, 0177000);
    rh->write(Rh70::BAE, 077);
    rh->write(Rh70::WC, uint16_t(-512));
    rh->writeByte(Rh70::CS1, IE | RCOM | GO);
    serviceAll();
    TEST_ASSERT_EQUAL_HEX16(NEM, rh->read(Rh70::CS2) & NEM);
    TEST_ASSERT_EQUAL_HEX16(TRE | SC, rh->read(Rh70::CS1) & (TRE | SC));
    TEST_ASSERT_TRUE(rh->requesting());
    rh->acknowledge();
    rh->writeByte(Rh70::CS1 + 1, TRE >> 8);
    TEST_ASSERT_EQUAL_HEX16(0, rh->read(Rh70::CS1) & (TRE | SC));
    TEST_ASSERT_EQUAL_HEX16(0, rh->read(Rh70::CS2) & NEM);
}

// Drive 1 has no pack: no MOL, and a read ends in a drive error with an
// attention, which a drive clear takes away. Drive 2 is absent.
void test_offline_and_absent() {
    rh->write(Rh70::CS2, 1);
    TEST_ASSERT_EQUAL_HEX16(DRY | DPR, rh->read(Rh70::DS));
    rh->write(Rh70::WC, uint16_t(-256));
    rh->write(Rh70::CS1, IE | RCOM | GO);
    TEST_ASSERT_TRUE(rh->requesting());
    TEST_ASSERT_EQUAL_HEX16(ERR | ATA, rh->read(Rh70::DS) & (ERR | ATA));
    TEST_ASSERT_EQUAL_HEX16(UNS, rh->read(Rh70::ER1));
    TEST_ASSERT_EQUAL_HEX16(TRE, rh->read(Rh70::CS1) & TRE);
    rh->acknowledge();
    rh->write(Rh70::CS1, TRE | DCLR | GO);
    TEST_ASSERT_EQUAL_HEX16(0, rh->read(Rh70::ER1));
    TEST_ASSERT_EQUAL_HEX16(0, rh->read(Rh70::DS) & (ERR | ATA));
    TEST_ASSERT_EQUAL_HEX16(0, rh->read(Rh70::CS1) & (TRE | SC));
    rh->write(Rh70::CS2, 2);
    TEST_ASSERT_EQUAL_HEX16(0, rh->read(Rh70::DS));
    TEST_ASSERT_EQUAL_HEX16(NED, rh->read(Rh70::CS2) & NED);
}

// CS2's controller clear: BAE too, which an 18-bit boot does not write.
void test_controller_clear() {
    rh->write(Rh70::BAE, 017);
    rh->write(Rh70::CS1, IE);
    rh->write(Rh70::CS2, CLR);
    TEST_ASSERT_EQUAL_HEX16(0, rh->read(Rh70::BAE));
    TEST_ASSERT_EQUAL_HEX16(DONE, rh->read(Rh70::CS1) & (DONE | IE));
    TEST_ASSERT_EQUAL_HEX16(0, rh->read(Rh70::DS) & VV);
}

}  // namespace

// Drive 0 holds a whole RP06 pack, each byte its block number and offset.
void setUp() {
    host = new FakeHost();
    rh = new Rh70(*host);
    host->pack[0].resize(PACK);
    for (uint32_t i = 0; i < PACK; ++i)
        host->pack[0][i] = packByte(i);
    rh->reset();
}

void tearDown() {
    delete rh;
    delete host;
}

int main(int, char **) {
    UNITY_BEGIN();
    RUN_TEST(test_boot_block);
    RUN_TEST(test_search_attention);
    RUN_TEST(test_read_22bit);
    RUN_TEST(test_cs1_address_bits);
    RUN_TEST(test_write_partial);
    RUN_TEST(test_nem_and_tre);
    RUN_TEST(test_offline_and_absent);
    RUN_TEST(test_controller_clear);
    return UNITY_END();
}
