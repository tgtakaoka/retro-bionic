#ifndef __PINS_H8500_H__
#define __PINS_H8500_H__

// The pins both boards share. Each chip's pins header adds its data bus.

// P30-P33 and P34-P37, one read of GPIO7, through the address muxes.
#define PORT_ADDR 7        /* GPIO7 */
#define ADDR_gp 0          /* P7.00-P7.03, P7.16-P7.19 */
#define ADDR_gm 0x000F000F /* P30-P33, P34-P37 */
#define ADDR_vp 0
#define PIN_AM0 10  /* P7.00 */
#define PIN_AM1 12  /* P7.01 */
#define PIN_AM2 11  /* P7.02 */
#define PIN_AM3 13  /* P7.03 */
#define PIN_AH0 8   /* P7.16 */
#define PIN_AH1 7   /* P7.17 */
#define PIN_AH2 36  /* P7.18 */
#define PIN_AH3 37  /* P7.19 */
// The strobes and the system clock ø, one read of GPIO9.
#define PIN_AS 2      /* P9.04 */
#define PIN_RD 3      /* P9.05 */
#define PIN_HWR 4     /* P9.06 */
#define PIN_LWR 33    /* P9.07 */
#define PIN_PHI 5     /* P9.08 */
#define PORT_CNTL 9   /* GPIO9 */
#define CNTL_gp 4     /* P9.04-P9.08 */
#define CNTL_gm 0x1F  /* P9.04-P9.08 */
#define CNTL_vp 0
#define PIN_EXTAL 29  /* P9.31 */
#define PIN_IRQ0 6    /* P7.10 */
#define PIN_NMI 9     /* P7.11 */
#define PIN_WAIT 32   /* P7.12 */
#define PIN_RES 28    /* P8.18 */
#define PIN_ASEL0 31  /* P8.22 */

#include "pins.h"
#include "pwm_clock.h"
#include "regs_h8500.h"

namespace debugger {
namespace h8500 {

// What tells the chips apart beyond their buses: the address lines, the
// registers the setup writes, and the EXTAL range.
struct ChipH8500 {
    const char *name;
    // libasm's CPU: the H8/530 has the H8/536's E clock and 1 Mbyte.
    const char *cpu;
    uint32_t addrMask;
    // Wait-state control register: H'F8 selects the pin wait mode with no
    // programmed waits.
    uint16_t wcr;
    // Where #IRQ0's pin function is enabled.
    uint16_t irq0eReg;
    uint8_t irq0eBit;
    // The refresh control register, 0 if none: reset enables refresh
    // cycles and a TP state before T1, which the setup turns off.
    uint16_t rfshcr;
    // EXTAL's range: the system clock ø is EXTAL/2 and the chips are
    // dynamic.
    uint32_t extalMinHz;
    uint32_t extalMaxHz;
};

// What the registers ask of either chip's pins, and what needs no bus
// cycle of its own.
struct PinsH8500 : Pins {
    using Clock = PwmClock<PIN_EXTAL>;

    PinsH8500(const ChipH8500 &chip);

    // EXTAL runs free and the CPU waits in Tw: nothing to clock.
    void idle() override {}

    uint32_t clockInput() const override { return _clockInput; }
    bool setClockInput(uint32_t hz) override;
    void assertInt(uint8_t name) override;
    void negateInt(uint8_t name) override;
    void setBreakInst(uint32_t addr) const override;

    const ChipH8500 &chip() const { return _chip; }
    uint32_t wrap(uint32_t addr) const { return addr & _chip.addrMask; }

    // Where an injected sequence leaves off: back at its own origin, or --
    // given as a plain address -- the target of the jump it ends with.
    static constexpr uint32_t EXIT_ORG = UINT32_MAX;

    // Run |inst| on the parked CPU: its reads inside the window are fed
    // from |inst| by address, the prefetch just past it gets NOPs, other
    // reads come from memory, and every write is captured, never stored.
    // The first |max| bytes written go to |buf| and their addresses to
    // |addrs|; the count captured is returned. |org| is where the CPU is
    // parked, and is advanced to where the sequence leaves off. Every
    // sequence ends in a taken jump.
    virtual void execInst(const uint8_t *inst, uint_fast8_t len,
            uint32_t &org, uint32_t exit) = 0;
    virtual uint_fast8_t captureWrites(const uint8_t *inst, uint_fast8_t len,
            uint8_t *buf, uint32_t *addrs, uint_fast8_t max, uint32_t &org,
            uint32_t exit) = 0;
    // Whether the last sequence ended anywhere but its exit.
    bool cutShort() const { return _cutShort; }
    // Complete the vector read the CPU is parked in with |handler|, and
    // park it again at the handler's first fetch.
    virtual bool answerVector(uint32_t vecAddr, uint32_t handler) = 0;

protected:
    const ChipH8500 &_chip;
    bool _cutShort = false;
    // EXTAL's rate, and the Teensy cycles in one of its clocks.
    uint32_t _clockInput;
    uint32_t _clockCycles;
    Clock _clock;
    uint32_t _startAt = UINT32_MAX;

    // The pins only this chip has, at reset.
    virtual void resetBusPins() = 0;
    bool setupBus();
};

// The bus cycles of either chip, |SIGNALS| its bus.
template <typename SIGNALS>
struct PinsH8500Engine : PinsH8500 {
    using Signals = SIGNALS;

    PinsH8500Engine(const ChipH8500 &chip) : PinsH8500(chip) {}

    bool step(bool show) override;
    void run() override;
    void printCycles() override;

    void execInst(const uint8_t *inst, uint_fast8_t len, uint32_t &org,
            uint32_t exit) override;
    uint_fast8_t captureWrites(const uint8_t *inst, uint_fast8_t len,
            uint8_t *buf, uint32_t *addrs, uint_fast8_t max, uint32_t &org,
            uint32_t exit) override;
    bool answerVector(uint32_t vecAddr, uint32_t handler) override;

private:
    void resetPins() override;
    void printBacktrace() override;
    const SignalsImpl *findBacktraceStart() override;
    // Marks the ring's fetches and lists the instructions that ran in
    // |_ran|; returns how many ran. |_startAt| is where the first read is
    // known to start one.
    uint_fast8_t markFetches();
    // An instruction that ran, and the cycle that fetched its first byte:
    // a 16-bit bus fetches two 1-byte ones in one cycle.
    struct Ran {
        uint32_t addr;
        uint8_t cycle;
    } _ran[Cycles::MAX_CYCLES * 2];
    bool loop();
    uint32_t isException(const Signals *s, RegsH8500::Frame &frame,
            const Signals *&from) const;
    bool isBreak(const Signals *s, RegsH8500::Frame &frame,
            const Signals *&from) const;
    bool isHalt(const Signals *s, RegsH8500::Frame &frame,
            const Signals *&from) const;
    bool maskBreak(Signals *s, const RegsH8500::Frame &frame);
    bool isVector(const Signals *s, uint32_t vec) const;
    bool findFrame(const Signals *s, RegsH8500::Frame &frame,
            const Signals *&from) const;

    Signals *prepareCycle();
    // Gives up after |clocks| without #AS: the CPU sleeps or halted.
    Signals *prepareCycle(uint_fast16_t clocks);
    Signals *resumeCycle(uint32_t addr);
    Signals *completeCycle(Signals *s);
    void serveRead(Signals *s);
    void storeWrite(Signals *s);
    void injectInst(Signals *s, const uint8_t *inst, uint_fast8_t len,
            uint32_t org) const;
    uint_fast8_t execute(const uint8_t *inst, uint_fast8_t len, uint8_t *buf,
            uint32_t *addrs, uint_fast8_t max, uint32_t &org, uint32_t exit);
    bool suspend(uint32_t org);
};

}  // namespace h8500
}  // namespace debugger
#endif /* __PINS_H8500_H__ */

// Local Variables:
// mode: c++
// c-basic-offset: 4
// tab-width: 4
// End:
// vim: set ft=cpp et ts=4 sw=4:
