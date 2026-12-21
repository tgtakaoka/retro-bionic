// Host-side test of the injected sequence builder: `pio test -e native`.

#include <unity.h>

#include "seq.h"

using namespace debugger;

namespace {

struct Bytes final : Seq<Bytes, uint8_t, 16> {
    constexpr Bytes &nop() { return put(0x00); }
    constexpr Bytes &jp(uint16_t to) { return put(0xC3).le16(to); }
};

struct Words final : Seq<Words, uint16_t, 4> {
    constexpr Words &movImm(uint16_t v) { return put({012700, v}); }
};

constexpr auto PARK = Bytes().nop().jp(0x1234);
static_assert(PARK.size() == 4 && PARK[1] == 0xC3 && PARK[3] == 0x12);

void test_byte_order() {
    const auto seq =
            Bytes().be16(0x0102).le16(0x0304).be32(0x05060708).le32(0x090A0B0C);
    const uint8_t want[] = {1, 2, 4, 3, 5, 6, 7, 8, 12, 11, 10, 9};
    TEST_ASSERT_EQUAL_UINT8(sizeof(want), seq.size());
    TEST_ASSERT_EQUAL_HEX8_ARRAY(want, seq.data(), sizeof(want));
}

void test_grow() {
    Bytes seq;
    for (uint8_t i = 0; i < 3; ++i)
        seq.put({0xA0, i});
    seq.jp(0xFFFE);
    const uint8_t want[] = {0xA0, 0, 0xA0, 1, 0xA0, 2, 0xC3, 0xFE, 0xFF};
    TEST_ASSERT_EQUAL_UINT8(sizeof(want), seq.size());
    TEST_ASSERT_EQUAL_HEX8_ARRAY(want, seq.data(), sizeof(want));
}

void test_words() {
    const auto seq = Words().movImm(0xABCD).movImm(1);
    const uint16_t want[] = {012700, 0xABCD, 012700, 1};
    TEST_ASSERT_EQUAL_UINT8(4, seq.size());
    TEST_ASSERT_EQUAL_HEX16_ARRAY(want, seq.data(), 4);
}

}  // namespace

void setUp() {}
void tearDown() {}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_byte_order);
    RUN_TEST(test_grow);
    RUN_TEST(test_words);
    return UNITY_END();
}
