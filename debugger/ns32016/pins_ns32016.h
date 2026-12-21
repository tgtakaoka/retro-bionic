#ifndef __PINS_NS32016_H__
#define __PINS_NS32016_H__

// The BionicNS32016 board; the BionicNS32081 board adds the FPU on the
// CPU's slave bus, which the Teensy does not see.
#define PORT_AD 6    /* GPIO6 */
#define AD_gp 16     /* P6.16-P6.31 */
#define AD_gm 0xFFFF /* P6.16-P6.31 */
#define AD_vp 0      /* AD0-AD15 */
#define PIN_AD0 19   /* P6.16 */
#define PIN_AD1 18   /* P6.17 */
#define PIN_AD2 14   /* P6.18 */
#define PIN_AD3 15   /* P6.19 */
#define PIN_AD4 40   /* P6.20 */
#define PIN_AD5 41   /* P6.21 */
#define PIN_AD6 17   /* P6.22 */
#define PIN_AD7 16   /* P6.23 */
#define PIN_AD8 22   /* P6.24 */
#define PIN_AD9 23   /* P6.25 */
#define PIN_AD10 20  /* P6.26 */
#define PIN_AD11 21  /* P6.27 */
#define PIN_AD12 38  /* P6.28 */
#define PIN_AD13 39  /* P6.29 */
#define PIN_AD14 26  /* P6.30 */
#define PIN_AD15 27  /* P6.31 */
// A16-A23 share P30-P33 through a 74AHCT157: ASEL low A16-A19, high
// A20-A23. ST0-ST3 are on the same port, so one read takes both.
#define PORT_AH 7  /* GPIO7 */
#define AH_gp 0    /* P7.00-P7.03 */
#define AH_gm 0xF  /* P7.00-P7.03 */
#define AH_vp 0    /* A16-A19 or A20-A23 */
#define PIN_AH0 10 /* P7.00 P30 */
#define PIN_AH1 12 /* P7.01 P31 */
#define PIN_AH2 11 /* P7.02 P32 */
#define PIN_AH3 13 /* P7.03 P33 */
#define PORT_ST 7  /* GPIO7 */
#define ST_gp 16   /* P7.16-P7.19 */
#define ST_gm 0xF  /* P7.16-P7.19 */
#define ST_vp 0    /* ST0-ST3 */
#define PIN_ST0 8  /* P7.16 P34 */
#define PIN_ST1 7  /* P7.17 P35 */
#define PIN_ST2 36 /* P7.18 P36 */
#define PIN_ST3 37 /* P7.19 P37 */
// The strobes in one read of GPIO9.
#define PORT_CNTL 9   /* GPIO9 */
#define CNTL_gp 4     /* P9.04-P9.07 */
#define CNTL_gm 0xF   /* P9.04-P9.07 */
#define CNTL_vp 0     /* #ADS #DS #DDIN #HBE */
#define PIN_ADS 2     /* P9.04 P40 */
#define PIN_DS 3      /* P9.05 P41 */
#define PIN_DDIN 4    /* P9.06 P42 */
#define PIN_HBE 33    /* P9.07 P43 */
#define CNTL_ADS 0x1  /* in CNTL */
#define CNTL_DS 0x2   /* in CNTL */
#define CNTL_DDIN 0x4 /* in CNTL */
#define CNTL_HBE 0x8  /* in CNTL */
// #PFS and U/#S ride GPIO6 with AD0-AD15.
#define PIN_PFS 0     /* P6.03 P44 */
#define PIN_US 1      /* P6.02 P45 */
#define US_bm (1 << 2) /* in GPIO6 */
#define PIN_CLK 5     /* P9.08 P46, FlexPWM2_1_A */
#define PIN_ASEL 29   /* P9.31 P47 */
#define PIN_INT 6     /* P7.10 P50 */
#define PIN_NMI 9     /* P7.11 P51 */
#define PIN_RDY 32    /* P7.12 P52 */
#define PIN_RST 28    /* P8.18 P53 */
// The FPU's own #RST, unconnected on the BionicNS32016. Older boards have
// the CPU's #HLDA here, an output: cut it first.
#define PIN_FRST 31   /* P8.22 P54 */
#define PORT_RST 8    /* GPIO8 */
#define RST_gp 18     /* P8.18, P8.22 */
#define RST_gm 0x11   /* P8.18, P8.22 */
// #AT as #RST rises, low for address translation; then the CPU's #SPC.
#define PIN_AT 30     /* P8.23 P55 */

#include "pins.h"
#include "pwm_clock.h"
#include "signals_ns32016.h"
#include "devs_ns32016.h"
#include "mmu_ns32016.h"

namespace debugger {
namespace ns32016 {

struct RegsNs32016;

struct PinsNs32016 final : Pins {
    PinsNs32016(bool fpu);
    // In DTCM: the heap is behind the cache, where a miss can take longer
    // than a bus cycle has to spare.
    static void *operator new(size_t size);
    static void operator delete(void *) {}
    // The NS32081 board: CFG.F set, F0-F7 and FSR saved.
    bool fpu() const { return _fpu; }

    // The clock runs by itself: the CPU is dynamic and must never stop.
    void idle() override {}
    bool step(bool show) override;
    void run() override;

    void printCycles() override;
    uint32_t clockInput() const override { return _clockInput; }
    bool setClockInput(uint32_t hz) override;
    void assertInt(uint8_t name) override;
    void negateInt(uint8_t name) override;
    void setBreakInst(uint32_t addr) const override;

    // A read the debugger answers by address while a sequence runs.
    struct Keyed {
        uint32_t addr;
        uint16_t data;
    };
    // Run |inst| on the CPU parked at |org|: its fetches inside the window
    // are fed from |inst| by address, other fetches get NOPs, reads of a
    // |keys| address get that word and other reads 0, and every write is
    // captured, never stored. The first |max| bytes written go to |buf|.
    // The sequence ends in a taken branch; the CPU parks on the
    // non-sequential fetch of |exit|, which |org| becomes.
    void execInst(const uint8_t *inst, uint_fast8_t len, uint32_t &org,
            uint32_t exit, const Keyed *keys = nullptr,
            uint_fast8_t nkeys = 0);
    uint_fast8_t captureWrites(const uint8_t *inst, uint_fast8_t len,
            uint8_t *buf, uint_fast8_t max, uint32_t &org, uint32_t exit,
            const Keyed *keys = nullptr, uint_fast8_t nkeys = 0);

private:
    const bool _fpu;
    PwmClock<PIN_CLK> _clock;
    // Address translation timing, which the CPU takes at reset: #DS is the
    // #FLT input.
    bool _xlat = false;
    bool _running = false;
    // The program runs with the MMU on: #FLT holds each cycle in Tmmu until
    // checkCycle().
    bool _checking = false;
    // From a trap the debugger takes until the program goes on: no interrupts.
    bool _inTrap = false;
    // #FLT still holds a cycle whose page is there.
    bool _held = false;
    // The cycle's #PFS count is still to be read.
    bool _pfsDue = false;
    // A write to memory not stored yet.
    struct {
        uint32_t addr;
        uint16_t data;
        uint8_t lanes;  // 0 for none, 3 for a word
    } _store = {};
    Signals *fastCycle(Signals *s, uint32_t timeoutCycles);
    void storeNow();
    // Where the cycle's address is in memory.
    uint32_t _phys = 0;
    MmuNs32016 _mmu;
    // The devices that ask for #INT, by name.
    uint32_t _ints = 0;
    BlockDisk *disk() const { return static_cast<DevsNs32016 *>(_devs)->blocks(); }
    MmuSwitch *mmuSwitch() const { return static_cast<DevsNs32016 *>(_devs)->mmu(); }
    Signals *startCycle();
    Signals *prepareXlat(uint32_t timeoutCycles);
    Signals *captureXlat(Signals *s, uint32_t timeoutCycles);
    void settleXlat() const;
    void endXlat(uint32_t start) const;
    void releaseFlt() const;
    Signals *checkCycle(Signals *s);
    void setRunning(bool running);
    uint32_t _clockInput;
    // The cycle the CPU is held in, RDY low.
    Signals _parked;

    void resetPins() override;
    const SignalsImpl *findBacktraceStart() override;
    void printBacktrace() override;

    // Instructions the CPU has begun, less the debugger's own in a trap it
    // passed on.
    uint16_t begun() const;
    uint16_t _begunSkip = 0;
    // begun() where the run stopped.
    uint16_t _begunEnd = 0;
    // The last non-sequential fetch the full ring let go, where the code it
    // starts with began.
    uint32_t _lostAddr = 0;
    uint16_t _lostBegun = 0;
    // Instructions at the start of the backtrace not to show.
    uint32_t _hidden = 0;
    void settleBegun() const;

    RegsNs32016 *regs() const;
    // The clock's period in PWM counts, as reset set it.
    uint32_t _period = 0;
    void waitCount(uint32_t target) const;
    void park(Signals *s);
    Signals *resumeCycle();
    Signals *prepareCycle(uint32_t timeoutCycles);
    Signals *prepareCycle();
    void serveCycle(Signals *s);
    Signals *nextCycle(uint32_t timeoutCycles);
    Signals *nextCycle();
    void serveRead(Signals *s);
    void storeWrite(Signals *s);
    uint_fast8_t execute(const uint8_t *inst, uint_fast8_t len, uint8_t *buf,
            uint_fast8_t max, uint32_t &org, uint32_t exit, const Keyed *keys,
            uint_fast8_t nkeys);
    // A trap or interrupt entry as the bus shows it.
    struct Entry {
        const Signals *push;  // the PSR
        const Signals *ack;   // an interrupt's acknowledge, or null
        uint32_t dispatch;    // where its dispatch entry is
        uint16_t mod;
        uint16_t offset;
    };
    struct Frame {
        uint32_t pc;
        uint16_t mod;
        uint16_t psr;
    };
    // An NMI asserted by a halt and not yet acknowledged.
    bool _nmiPending = false;
    // The level #INT is to have.
    bool _int = false;
    void driveInt() const;
    // The program's handler for the trap parked in.
    uint32_t _handler = 0;
    bool trapEntry(const Signals *s, Entry &entry) const;
    bool takeTrap(Signals *s, const Entry &entry, Frame &frame);
    void forwardTrap();
    bool breakEntry(const Entry &entry) const;
    bool nmiAck(const Signals *ack) const;
    bool suspend(Signals *s);
    bool loop();
};

}  // namespace ns32016
}  // namespace debugger
#endif /* __PINS_NS32016_H__ */

// Local Variables:
// mode: c++
// c-basic-offset: 4
// tab-width: 4
// End:
// vim: set ft=cpp et ts=4 sw=4:
