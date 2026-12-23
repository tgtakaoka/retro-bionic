#include "qs_i8086.h"
#include <DMAChannel.h>
#include "debugger.h"

namespace debugger {
namespace i8086 {

namespace {

// On the P8086 boards QS0 is P7.16 and QS1 P9.06 on the fast ports, which
// DMA can't read; their slow ports are GPIO2 and GPIO4. One DMA request
// reads QS1, then QS0, 0x8000 below it, into a slot of the ring; two
// channels would take two requests, too many for a CLK period. The
// N80C186 boards have both on GPIO4, so a slot is that one word.
constexpr uint32_t QS0_BIT = 16;
constexpr uint32_t QS1_BIT = 6;
constexpr uint32_t QS_80186_BIT = 4;  // QS1:QS0 at bits 5:4
static_assert(IMXRT_GPIO4_ADDRESS - IMXRT_GPIO2_ADDRESS == 0x8000,
        "GPIO4 at GPIO2+0x8000");

// The sample, in bus clocks after CLK's rising edge: QS changes some 100 ns
// after it, and the two reads take some 50 ns.
constexpr uint16_t DELAY = 12;

// Each slot holds QS1's port, then QS0's, or on the N80C186 boards GPIO4
// alone; circular addressing wants the ring aligned to its size. The ring
// is in DTCM: a slot's two reads and writes take 159ns there, 173ns into
// OCRAM, and must fit a 6 MHz period, 167ns (bench).
constexpr uint32_t SLOT_BYTES = 8;
constexpr uint32_t SLOT_80186_BYTES = 4;
constexpr uint32_t RING_BYTES = QsTracker::SAMPLES * SLOT_BYTES;
uint32_t ring[QsTracker::SAMPLES * 2] __attribute__((aligned(RING_BYTES)));

DMAChannel dma;

// FlexPWM2 submodule 0 is the delay timer: XBAR1 restarts its count at
// CLK's rising edge, and its VAL2 compare asks for a sample.
auto &delay_sm = IMXRT_FLEXPWM2.SM[0];

void xbar_connect(uint8_t out, uint8_t in) {
    auto sel = &XBARA1_SEL0 + out / 2;
    const auto shift = (out & 1) * 8;
    *sel = (*sel & ~(0xFF << shift)) | (in << shift);
}

uint32_t index_of(uint32_t slot) {
    const auto p = static_cast<const uint8_t *>(dma.destinationAddress());
    return ((p - reinterpret_cast<const uint8_t *>(ring)) / slot) %
           QsTracker::SAMPLES;
}

// Each request is a whole major loop, so the source comes back through
// SLAST; the destination goes on round the ring.
void set_tcd(uint32_t slot) {
    const auto pair = slot == SLOT_BYTES;
    auto tcd = dma.TCD;
    tcd->ATTR_SRC = 2;  // 32-bit
    tcd->ATTR_DST = ((31 - __builtin_clz(QsTracker::SAMPLES * slot)) << 3) | 2;
    tcd->SADDR = &GPIO4_PSR;
    tcd->SOFF = pair ? -0x8000 : 0;
    tcd->NBYTES = slot;
    tcd->SLAST = pair ? 0x10000 : 0;
    tcd->DADDR = ring;
    tcd->DOFF = 4;
    tcd->CITER = 1;
    tcd->BITER = 1;
    tcd->DLASTSGA = 0;
    tcd->CSR = 0;
}

// Each request XBAR1 output 0 makes takes a sample.
void start_dma(uint32_t slot) {
    dma.begin(true);
    set_tcd(slot);
    dma.triggerAtHardwareEvent(DMAMUX_SOURCE_XBAR1_0);
    dma.enable();
}

void begin_80186() {
    CCM_CCGR3 |= CCM_CCGR3_GPIO4(CCM_CCGR_ON);
    CCM_CCGR2 |= CCM_CCGR2_XBAR1(CCM_CCGR_ON);
    IOMUXC_GPR_GPR29 &= ~(3U << QS_80186_BIT);
    xbar_connect(
            XBARA1_OUT_DMA_CH_MUX_REQ30, XBARA1_IN_FLEXPWM3_PWM3_OUT_TRIG0);
    XBARA1_CTRL0 = (XBARA1_CTRL0 & 0xFF00) | XBARA_CTRL_EDGE0(1) |
                   XBARA_CTRL_DEN0;
}

}  // namespace

// FlexPWM3 submodule 1, CLK's, triggers when it counts VAL2, its rising
// edge; set again on every reset, which sets the PWM up anew.
void QsTracker::begin() {
    if (_board != N80C186)
        IMXRT_FLEXPWM3.SM[1].TCTRL |= FLEXPWM_SMTCTRL_OUT_TRIG_EN(1 << 2);
    if (_started)
        return;
    _started = true;
    if (_board == N80C186) {
        begin_80186();
        start_dma(SLOT_80186_BYTES);
        return;
    }
    CCM_CCGR0 |= CCM_CCGR0_GPIO2(CCM_CCGR_ON);
    CCM_CCGR3 |= CCM_CCGR3_GPIO4(CCM_CCGR_ON);
    CCM_CCGR2 |= CCM_CCGR2_XBAR1(CCM_CCGR_ON);
    CCM_CCGR4 |= CCM_CCGR4_PWM2(CCM_CCGR_ON);
    // The pads go to their slow ports; nothing else reads them.
    IOMUXC_GPR_GPR27 &= ~(1U << QS0_BIT);
    IOMUXC_GPR_GPR29 &= ~(1U << QS1_BIT);
    // The delay timer restarts from 0 at each rising edge and never wraps
    // within a CLK period, so it never reloads: values load at once.
    IMXRT_FLEXPWM2.MCTRL &= ~FLEXPWM_MCTRL_RUN(1);
    delay_sm.CTRL2 = FLEXPWM_SMCTRL2_INIT_SEL(3);  // EXT_SYNC
    delay_sm.CTRL = FLEXPWM_SMCTRL_FULL | FLEXPWM_SMCTRL_LDMOD;
    delay_sm.INIT = 0;
    delay_sm.VAL1 = 0x7FFF;
    delay_sm.VAL2 = DELAY;
    delay_sm.TCTRL = FLEXPWM_SMTCTRL_OUT_TRIG_EN(1 << 2);
    IMXRT_FLEXPWM2.MCTRL |= FLEXPWM_MCTRL_LDOK(1);
    IMXRT_FLEXPWM2.MCTRL |= FLEXPWM_MCTRL_RUN(1);
    // XBAR1 restarts the delay timer at each rising trigger, and output 0
    // turns each delayed one into a DMA request.
    xbar_connect(XBARA1_OUT_FLEXPWM2_PWM0_EXT_SYNC,
            XBARA1_IN_FLEXPWM3_PWM2_OUT_TRIG0);
    xbar_connect(XBARA1_OUT_DMA_CH_MUX_REQ30, XBARA1_IN_FLEXPWM2_PWM1_OUT_TRIG0);
    XBARA1_CTRL0 = (XBARA1_CTRL0 & 0xFF00) | XBARA_CTRL_EDGE0(1) |
                   XBARA_CTRL_DEN0;
    start_dma(SLOT_BYTES);
}

void QsTracker::freeze(uint32_t last) {
    if (_frozen)
        return;
    _stopCycle = last;
    _frozen = true;
    dma.disable();
    _stopIndex = index_of(_board == N80C186 ? SLOT_80186_BYTES : SLOT_BYTES);
}

void QsTracker::thaw() {
    if (!_frozen)
        return;
    _frozen = false;
    dma.enable();
}

uint8_t QsTracker::sampleAt(uint32_t back) const {
    const auto i = (_stopIndex - 1 - back) % SAMPLES;
    if (_board == N80C186)
        return (ring[i] >> QS_80186_BIT) & 3;
    return ((ring[i * 2 + 1] >> QS0_BIT) & 1) |
           (((ring[i * 2] >> QS1_BIT) & 1) << 1);
}

uint16_t QsTracker::delay() const {
    return _board == N80C186 ? 0 : DELAY;
}

}  // namespace i8086
}  // namespace debugger

// Local Variables:
// mode: c++
// c-basic-offset: 4
// tab-width: 4
// End:
// vim: set ft=cpp et ts=4 sw=4:
