// Host-side test of the MC68HC08 cycle tracker: `pio test -e native`.
//
// Each case feeds the cycles a run makes and checks which of them fetch
// the next opcode, as debugger/mc6805/mc68hc08.txt has them.

#include <unity.h>

#include "mc6805/inst_mc68hc08.cpp"
#include "mc6805/track_mc68hc08.h"

using namespace debugger::mc68hc08;

namespace {

TrackMc68HC08 track;

constexpr bool R = false;
constexpr bool W = true;

// Feeds one cycle; returns whether it fetched the next opcode.
bool cycle(bool write, uint8_t data = 0) {
    const auto c = track.track(write, data);
    TEST_ASSERT_NOT_EQUAL(TrackMc68HC08::LOST, c);
    return c == TrackMc68HC08::FETCH;
}

void test_straight() {
    track.begin(0xA6);                 // LDA #$12   pP
    TEST_ASSERT_FALSE(cycle(R, 0x12));
    TEST_ASSERT_TRUE(cycle(R, 0xF7));  // STA ,X     Pw
    TEST_ASSERT_TRUE(cycle(R, 0x9D));  // fetches NOP before the write
    TEST_ASSERT_FALSE(cycle(W));
    TEST_ASSERT_TRUE(track.atStart());
    TEST_ASSERT_TRUE(cycle(R, 0x42));  // NOP        P
    TEST_ASSERT_TRUE(cycle(R, 0x20));  // MUL        Ppddd
    TEST_ASSERT_FALSE(cycle(R));
    TEST_ASSERT_FALSE(cycle(R));
    TEST_ASSERT_FALSE(cycle(R));
    TEST_ASSERT_FALSE(cycle(R));
    TEST_ASSERT_FALSE(cycle(R, 0xFE));  // BRA *      pdP
    TEST_ASSERT_FALSE(cycle(R));
    TEST_ASSERT_TRUE(cycle(R, 0x20));
    TEST_ASSERT_EQUAL_CHAR('p', track.expect());
}

void test_prefix() {
    track.begin(0x9E);                  // STA 1,SP  9E E7: pppw
    TEST_ASSERT_FALSE(cycle(R, 0xE7));  // second opcode byte
    TEST_ASSERT_FALSE(cycle(R, 0x01));
    TEST_ASSERT_TRUE(cycle(R, 0x9D));
    TEST_ASSERT_EQUAL_CHAR('w', track.expect());
    TEST_ASSERT_FALSE(cycle(W));
    TEST_ASSERT_TRUE(track.atStart());
}

void interrupt(uint8_t isr) {
    for (auto i = 0; i < 5; i++)
        TEST_ASSERT_FALSE(cycle(W));
    TEST_ASSERT_FALSE(cycle(R));  // hi(vector)
    TEST_ASSERT_FALSE(cycle(R));  // lo(vector)
    TEST_ASSERT_TRUE(cycle(R, isr));
    TEST_ASSERT_TRUE(track.atStart());
}

void test_interrupt() {
    track.begin(0xA6);         // LDA #n, replaced by an interrupt
    TEST_ASSERT_FALSE(cycle(R));  // repeats the opcode fetch
    interrupt(0x9D);
    TEST_ASSERT_TRUE(cycle(R, 0x9D));  // the ISR's NOP
}

void test_interrupt_after_push() {
    track.begin(0x87);                 // PSHA, Ps, replaced by an interrupt
    TEST_ASSERT_TRUE(cycle(R, 0xA6));  // the interrupt's first cycle
    TEST_ASSERT_FALSE(cycle(W));       // looks like PSHA's push
    for (auto i = 0; i < 4; i++)
        TEST_ASSERT_FALSE(cycle(W));
    TEST_ASSERT_FALSE(cycle(R));
    TEST_ASSERT_FALSE(cycle(R));
    TEST_ASSERT_TRUE(cycle(R, 0x9D));
}

void test_interrupt_after_undefined() {
    track.begin(0x9D);                 // NOP, replaced by an interrupt
    TEST_ASSERT_TRUE(cycle(R, 0x32));  // reads an undefined opcode
    interrupt(0x9D);
}

void test_wake() {
    track.begin(0x8F);                 // WAIT, P
    TEST_ASSERT_TRUE(cycle(R, 0xA6));
    interrupt(0x9D);                   // pushes at once
}

void test_unknown() {
    track.begin(0x32);
    TEST_ASSERT_TRUE(track.unknown());
    TEST_ASSERT_EQUAL(TrackMc68HC08::LOST, track.track(R, 0));
    track.begin(0x9E);
    TEST_ASSERT_EQUAL(TrackMc68HC08::LOST, track.track(R, 0x00));
    TEST_ASSERT_TRUE(track.unknown());
}

void test_out_of_step() {
    track.begin(0xF7);  // STA ,X  Pw
    TEST_ASSERT_TRUE(cycle(R, 0x9D));
    TEST_ASSERT_EQUAL(TrackMc68HC08::LOST, track.track(R, 0));  // a read for the write
}

}  // namespace

void setUp() {}
void tearDown() {}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_straight);
    RUN_TEST(test_prefix);
    RUN_TEST(test_interrupt);
    RUN_TEST(test_interrupt_after_push);
    RUN_TEST(test_interrupt_after_undefined);
    RUN_TEST(test_wake);
    RUN_TEST(test_unknown);
    RUN_TEST(test_out_of_step);
    return UNITY_END();
}
