// Host-side tests for one MC6829, against the data sheet's rules and
// programming examples: `pio test -e native -f "mc6809/test_mc6829"`.
// The board's eight chips (MmuMc6829) are a Device, checked on the
// bench by samples/mc6809/mc6829.asm.

#include <unity.h>

#include "mc6809/mc6829.h"

using namespace debugger::mc6809;

namespace {

// The data sheet's equates: the registers at $F800 of task 0.
constexpr uint16_t MMU = 0xF800;
constexpr uint16_t KV = MMU + Mc6829::KEY_VALUE;
constexpr uint16_t SBIT = MMU + Mc6829::SBIT;
constexpr uint16_t FUSE = MMU + Mc6829::FUSE;
constexpr uint16_t ACCESS = MMU + Mc6829::ACCESS_KEY;
constexpr uint16_t OPERAT = MMU + Mc6829::OPERATE_KEY;

void put(Mc6829 &mmu, uint16_t addr, uint8_t data, bool kva = false) {
    mmu.write(addr, true, kva, data);
}

uint8_t get(const Mc6829 &mmu, uint16_t addr, bool kva = false) {
    uint8_t data = 0xEE;
    TEST_ASSERT_TRUE(mmu.read(addr, true, kva, data));
    return data;
}

bool answers(const Mc6829 &mmu, uint16_t addr, bool kva = false) {
    uint8_t data;
    return mmu.read(addr, true, kva, data);
}

void run(Mc6829 &mmu) {
    mmu.cycle(false, false);
}

void setPage(Mc6829 &mmu, uint8_t task, uint8_t p, uint16_t pa) {
    put(mmu, ACCESS, task);
    put(mmu, MMU + p * 2, pa >> 8);
    put(mmu, MMU + p * 2 + 1, pa);
    put(mmu, ACCESS, 0);
}

// Example 2 for the one chip, key value 0: task 0's $XXXX is $1FXXXX.
void initialize(Mc6829 &mmu) {
    put(mmu, ACCESS, 0);
    for (auto p = 0; p < Mc6829::PAGES; ++p) {
        const uint16_t pa = 0x3E0 + p;
        put(mmu, MMU + p * 2, pa >> 8);
        put(mmu, MMU + p * 2 + 1, pa);
    }
    put(mmu, KV, 0, true);
}

// Out of reset the chip drives page $3FF for every task, S is set.
void test_reset() {
    Mc6829 mmu;
    TEST_ASSERT_TRUE(mmu.resetFlag());
    TEST_ASSERT_TRUE(mmu.sbit());
    TEST_ASSERT_EQUAL_UINT8(0, mmu.task());
    for (auto t = 0; t < 32; t += 5) {
        TEST_ASSERT_TRUE(mmu.drives(t));
        TEST_ASSERT_EQUAL_HEX16(0x3FF, mmu.page(t, 7));
    }
    TEST_ASSERT_EQUAL_INT8(-1, mmu.fuse());
}

// Registers need RA, A11-A15 high and task 0; $40-$47 need KVA.
void test_select() {
    Mc6829 mmu;
    uint8_t data;
    TEST_ASSERT_FALSE(mmu.read(ACCESS, false, false, data));
    TEST_ASSERT_FALSE(mmu.read(ACCESS & 0xF7FF, true, false, data));
    TEST_ASSERT_TRUE(mmu.read(ACCESS, true, false, data));
    TEST_ASSERT_FALSE(answers(mmu, KV));
    TEST_ASSERT_EQUAL_HEX8(0, get(mmu, KV, true));
    TEST_ASSERT_FALSE(answers(mmu, MMU + 0x4C));
    TEST_ASSERT_FALSE(answers(mmu, MMU + 0x7F));
    TEST_ASSERT_EQUAL_HEX8(1, get(mmu, SBIT));
    // S is read-only.
    put(mmu, SBIT, 0);
    TEST_ASSERT_TRUE(mmu.sbit());
}

void test_initialize() {
    Mc6829 mmu;
    initialize(mmu);
    TEST_ASSERT_FALSE(mmu.resetFlag());
    for (auto p = 0; p < Mc6829::PAGES; ++p)
        TEST_ASSERT_EQUAL_HEX16(0x3E0 + p, mmu.page(0, p));
    TEST_ASSERT_EQUAL_HEX8(0x03, get(mmu, MMU + 2));
    TEST_ASSERT_EQUAL_HEX8(0xE1, get(mmu, MMU + 3));
}

// Example 1: a chip given key value 2 serves tasks 8-11; the window and
// the keys answer only for those; writes to the keys always land.
void test_key_value() {
    Mc6829 mmu;
    put(mmu, KV, 2, false);  // no KVA, no write
    TEST_ASSERT_TRUE(mmu.resetFlag());
    put(mmu, KV, 2, true);
    TEST_ASSERT_FALSE(mmu.resetFlag());
    TEST_ASSERT_EQUAL_HEX8(2, get(mmu, KV, true));
    TEST_ASSERT_FALSE(mmu.drives(0));
    TEST_ASSERT_TRUE(mmu.drives(9));
    TEST_ASSERT_FALSE(mmu.drives(12));
    // Access key 0: another chip's task.
    TEST_ASSERT_FALSE(answers(mmu, ACCESS));
    TEST_ASSERT_EQUAL(Mc6829::NO_CHANGE, mmu.write(MMU + 1, true, false, 5));
    // Example 3: task 9's $1000-$17FF is page 88 with PA20 set.
    put(mmu, ACCESS, 9);
    TEST_ASSERT_EQUAL(Mc6829::MAP_CHANGED, mmu.write(MMU + 4, true, false, 0x02));
    put(mmu, MMU + 5, 88);
    TEST_ASSERT_EQUAL_HEX16(0x258, mmu.page(9, 2));
    TEST_ASSERT_EQUAL_HEX8(0x02, get(mmu, MMU + 4));
    TEST_ASSERT_EQUAL_HEX8(88, get(mmu, MMU + 5));
    TEST_ASSERT_EQUAL_HEX8(9, get(mmu, ACCESS));
    // Task 8 untouched.
    TEST_ASSERT_EQUAL_HEX16(0, mmu.page(8, 2));
}

// Change from task 0 to task n: LDA #n, STA OPERATE, LDA #4, STA FUSE,
// JMP: the fuse reads 4, 3, 2, 1 over JMP's four cycles, and task n's
// opcode fetch finds it at 0.
void test_fuse_jmp() {
    Mc6829 mmu;
    initialize(mmu);
    put(mmu, OPERAT, 3);
    put(mmu, FUSE, 4);
    for (auto n = 4; n > 0; --n) {
        TEST_ASSERT_EQUAL_INT8(n, mmu.fuse());
        TEST_ASSERT_EQUAL_HEX8(n, get(mmu, FUSE));
        run(mmu);
        TEST_ASSERT_EQUAL_UINT8(0, mmu.task());
    }
    run(mmu);
    TEST_ASSERT_EQUAL_UINT8(3, mmu.task());
    TEST_ASSERT_FALSE(mmu.sbit());
    // No registers outside task 0.
    TEST_ASSERT_FALSE(answers(mmu, OPERAT));
}

// The OS's exit: STA FUSE with 1 right before RTI; RTI's opcode comes
// from task 0, its next cycle from the user's task. An interrupt's
// vector fetch maps task 0 and sets S again.
void test_fuse_rti_and_interrupt() {
    Mc6829 mmu;
    initialize(mmu);
    put(mmu, OPERAT, 2);
    put(mmu, FUSE, 1);
    run(mmu);  // RTI
    TEST_ASSERT_EQUAL_UINT8(0, mmu.task());
    run(mmu);  // the pull
    TEST_ASSERT_EQUAL_UINT8(2, mmu.task());
    mmu.cycle(false, true);
    TEST_ASSERT_EQUAL_UINT8(0, mmu.task());
    TEST_ASSERT_TRUE(mmu.sbit());
    mmu.cycle(false, true);
    run(mmu);
    TEST_ASSERT_EQUAL_UINT8(0, mmu.task());
    TEST_ASSERT_EQUAL_UINT8(2, mmu.operateKey());
}

// S gates the writes: a task 0 that the fuse left (operate key 0) reads
// the registers but can't change them.
void test_sbit_gate() {
    Mc6829 mmu;
    initialize(mmu);
    put(mmu, FUSE, 0);
    run(mmu);
    TEST_ASSERT_FALSE(mmu.sbit());
    TEST_ASSERT_EQUAL_UINT8(0, mmu.task());
    TEST_ASSERT_EQUAL_HEX8(0, get(mmu, SBIT));
    put(mmu, ACCESS, 5);
    TEST_ASSERT_EQUAL_UINT8(0, mmu.accessKey());
    TEST_ASSERT_EQUAL(Mc6829::NO_CHANGE, mmu.write(MMU, true, false, 1));
}

// A debugger's break or halt takes back its vector fetch.
void test_undo_vector() {
    Mc6829 mmu;
    initialize(mmu);
    put(mmu, OPERAT, 3);
    put(mmu, FUSE, 0);
    run(mmu);
    TEST_ASSERT_EQUAL_UINT8(3, mmu.task());
    mmu.cycle(false, true);
    TEST_ASSERT_EQUAL_UINT8(0, mmu.task());
    mmu.undoVector();
    TEST_ASSERT_EQUAL_UINT8(3, mmu.task());
    TEST_ASSERT_FALSE(mmu.sbit());
}

// BA high stops the fuse for its cycles and the one after; BA and BS
// both high map the DMA task.
void test_ba_high() {
    Mc6829 mmu;
    initialize(mmu);
    put(mmu, OPERAT, 2);
    put(mmu, FUSE, 1);
    mmu.cycle(true, true);
    TEST_ASSERT_EQUAL_UINT8(Mc6829::DMA_TASK, mmu.task());
    mmu.cycle(true, false);  // SYNC's acknowledge
    TEST_ASSERT_EQUAL_UINT8(0, mmu.task());
    run(mmu);  // BA just fell
    TEST_ASSERT_EQUAL_INT8(1, mmu.fuse());
    run(mmu);
    TEST_ASSERT_EQUAL_INT8(0, mmu.fuse());
    TEST_ASSERT_EQUAL_UINT8(0, mmu.task());
    run(mmu);
    TEST_ASSERT_EQUAL_UINT8(2, mmu.task());
    TEST_ASSERT_FALSE(mmu.watch());
}

// Reset keeps the map RAM.
void test_reset_keeps_map() {
    Mc6829 mmu;
    initialize(mmu);
    setPage(mmu, 0, 4, 0x123);
    mmu.reset();
    TEST_ASSERT_EQUAL_HEX16(0x3FF, mmu.page(0, 4));
    put(mmu, KV, 0, true);
    TEST_ASSERT_EQUAL_HEX16(0x123, mmu.page(0, 4));
}

}  // namespace

void setUp() {}
void tearDown() {}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_reset);
    RUN_TEST(test_select);
    RUN_TEST(test_initialize);
    RUN_TEST(test_key_value);
    RUN_TEST(test_fuse_jmp);
    RUN_TEST(test_fuse_rti_and_interrupt);
    RUN_TEST(test_sbit_gate);
    RUN_TEST(test_undo_vector);
    RUN_TEST(test_ba_high);
    RUN_TEST(test_reset_keeps_map);
    return UNITY_END();
}
