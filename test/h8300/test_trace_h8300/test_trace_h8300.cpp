// Host-side test of the H8/300 backtrace against bench bus cycles:
// `pio test -e native -f "h8300/*"`.

#include <unity.h>

#include <stdlib.h>
#include <string.h>
#include <algorithm>
#include <initializer_list>
#include <iterator>

#include "h8300/trace_h8300.cpp"

using debugger::h8300::TraceH8300;

namespace {

#include "rings.h"

TraceH8300 trace;

void load(const char *p) {
    trace.clear();
    for (; *p; p += 8) {
        const char addr[] = {p[1], p[2], p[3], p[4], 0};
        const char data[] = {p[5], p[6], 0};
        trace.add({uint16_t(strtoul(addr, nullptr, 16)),
                uint8_t(strtoul(data, nullptr, 16)), p[0] == 'R'});
    }
}

bool startsAt(const char *name, uint16_t addr) {
    const auto in = [addr](const auto &list) {
        return std::binary_search(std::begin(list), std::end(list), addr);
    };
    if (strcmp(name, "arith") == 0)
        return in(arith_starts);
    return strcmp(name, "echoitr") == 0 ? in(echoitr_starts)
                                        : in(mandelbrot_starts);
}

// The ring may begin inside an instruction; all others are the listing's.
void test_rings() {
    for (const auto &r : rings) {
        load(r.cycles);
        const auto n = trace.analyze(r.stop);
        char msg[64];
        snprintf(msg, sizeof(msg), "%s %04X", r.name, r.stop);
        TEST_ASSERT_GREATER_THAN_MESSAGE(10, n, msg);
        for (auto i = 1u; i < n; ++i) {
            snprintf(msg, sizeof(msg), "%s %04X: #%u %04X", r.name, r.stop, i,
                    trace.ran(i).addr);
            TEST_ASSERT_TRUE_MESSAGE(startsAt(r.name, trace.ran(i).addr), msg);
        }
        if (getenv("TRACE_PRINT")) {
            printf("%s %04X:", r.name, r.stop);
            for (auto i = 0u; i < n; ++i)
                printf(" %04X", trace.ran(i).addr);
            printf("\n");
        }
    }
}

void expect(const char *cycles, uint16_t stop,
        std::initializer_list<uint16_t> want) {
    load(cycles);
    const auto n = trace.analyze(stop);
    TEST_ASSERT_EQUAL(want.size(), n);
    auto i = 0u;
    for (const auto addr : want)
        TEST_ASSERT_EQUAL_HEX16(addr, trace.ran(i++).addr);
}

// BEQ fetches its target and isn't taken, then BRA: the word past a
// branch may be one itself.
void test_branches_in_a_row() {
    expect("R100047 R100110 R100240 R100304 R101200 R101300 R100400 R100500 "
           "R100800 R100900 R100A00 R100B00 ",
            0x100A, {0x1000, 0x1002, 0x1008});
}

// BRA to the next instruction fetches it twice.
void test_branch_to_next() {
    expect("R100040 R100100 R100200 R100300 R100200 R100300 R100400 R100500 ",
            0x1004, {0x1000, 0x1002});
}

// The interrupted instruction was fetched, and didn't run.
void test_interrupt() {
    expect("R100000 R100100 R1002F8 R100301 R100400 R100500 W0FFE10 W0FFF02 "
           "W0FFC80 W0FFD80 R000820 R000900 R200000 R200100 R200200 R200300 ",
            0x2002, {0x1000, 0x2000});
}

void test_lost() {
    load("R100000 R100100 R300000 R300100 R400000 R400100 R500000 R500100 "
         "R600000 R600100 R700000 R700100 ");
    TEST_ASSERT_EQUAL(0, trace.analyze(0x9000));
}

}  // namespace

void setUp() {}
void tearDown() {}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_rings);
    RUN_TEST(test_branches_in_a_row);
    RUN_TEST(test_branch_to_next);
    RUN_TEST(test_interrupt);
    RUN_TEST(test_lost);
    return UNITY_END();
}
