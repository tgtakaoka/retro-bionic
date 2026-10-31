# CPUs

Every processor this project targets — those already running, and the chips collected and
waiting for a board or a bus-cycle driver.

| | Meaning |
|---|---|
| ✅ | Supported. The `CPU` name is the identity string stored in the adapter board's EEPROM and printed by the boot banner as `* Bionic<identity> *`. |
| 🚧 | Planned. `Notes` gives the part number in hand, where there is one. |

**Architecture** is the directory in
[libasm](https://github.com/tgtakaoka/libasm); **Debugger** is the back-end directory under
[`debugger/`](../debugger), empty where no driver exists yet. Every planned architecture
already has an assembler and disassembler in libasm — the hardware and the bus driver are
the missing half.

**Variants** are dies the firmware tells apart at runtime, so one board and one identity can
report several parts.

The boards that boot an operating system from the SD card are listed in
[operating-systems.md](operating-systems.md).

## All targets

<table>
<thead>
<tr><th>Architecture</th><th>Debugger</th><th></th><th>CPU</th><th>Variants</th><th>Notes</th></tr>
</thead>
<tbody>
<tr><td><code>am29000</code></td><td></td><td>🚧</td><td><code>Am29205</code></td><td></td><td><code>AM29205-16KC</code>; external 16-bit bus variant of Am29k</td></tr>
<tr><td rowspan="3"><code>c166</code></td><td rowspan="3"></td><td>🚧</td><td><code>SAB80C166</code></td><td></td><td><code>SAB-80C166-M-T3</code></td></tr>
<tr><td>🚧</td><td><code>C167CR</code></td><td></td><td><code>SAB-C167CR-LM</code></td></tr>
<tr><td>🚧</td><td><code>XC164CS</code></td><td></td><td><code>SAK-XC164CS-16F40F</code>; 2.5 V core rail</td></tr>
<tr><td><code>cdp1802</code></td><td><code>cdp1802</code></td><td>✅</td><td><code>CDP1802</code></td><td><code>CDP1804A</code></td><td></td></tr>
<tr><td><code>cp1600</code></td><td><code>cp1600</code></td><td>✅</td><td><code>CP1610</code></td><td></td><td><code>CP1610</code>; +11 V and −2.2 V, and a non-overlapping two-phase +11 V clock from FlexPWM at 2.0 MHz</td></tr>
<tr><td><code>f3850</code></td><td><code>f3850</code></td><td>✅</td><td><code>F3850</code></td><td></td><td>Fairchild F8</td></tr>
<tr><td rowspan="4"><code>h8300</code></td><td rowspan="4"></td><td>🚧</td><td><code>H8/300</code></td><td></td><td><code>HD6413238F10</code></td></tr>
<tr><td>🚧</td><td><code>H8/300H</code></td><td></td><td><code>HD6413002F16</code>, <code>HD6433048F16</code></td></tr>
<tr><td>🚧</td><td><code>H8S/2000</code></td><td></td><td><code>HD64F2148FA20V</code></td></tr>
<tr><td>🚧</td><td><code>H8S/2600</code></td><td></td><td><code>HD64F2633F25V</code></td></tr>
<tr><td><code>h8500</code></td><td></td><td>🚧</td><td><code>H8/500</code></td><td></td><td><code>HD6415108F10V</code>, <code>HD6435368TFW35</code></td></tr>
<tr><td><code>h16</code></td><td><code>h16</code></td><td>✅</td><td><code>HD641016</code></td><td></td><td><code>HD641016CP10</code>; EXTAL from FlexPWM at 10 MHz, every cycle held by <code>#WAIT</code></td></tr>
<tr><td><code>i8048</code></td><td><code>i8048</code></td><td>✅</td><td><code>P8048</code></td><td><code>P8039</code>, <code>MSM80C39</code></td><td>Runs on <code>P8039</code>, <code>MSM80C39</code>; a <code>P8048</code> is untried. No absolute addressing, subtract or compare</td></tr>
<tr><td><code>i8051</code></td><td><code>i8051</code></td><td>✅</td><td><code>P8051</code></td><td><code>P80C51</code></td><td>Runs on <code>P8051</code>, <code>P80C51</code>. Clock-to-control-signal delay is about half a cycle</td></tr>
<tr><td rowspan="3"><code>i8080</code></td><td rowspan="2"><code>i8080</code></td><td>✅</td><td><code>P8080</code></td><td></td><td>Non-overlapping two-phase 12 V clock; <code>RESET</code> resumes from a HALT breakpoint</td></tr>
<tr><td>✅</td><td><code>P8085</code></td><td></td><td></td></tr>
<tr><td><code>i8086</code></td><td>✅</td><td><code>P8086</code></td><td><code>V30</code>, <code>V20</code></td><td>8080 emulation mode of the V30 and V20</td></tr>
<tr><td rowspan="8"><code>i8086</code></td><td><code>i8086</code></td><td>✅</td><td><code>P8086</code></td><td><code>8086</code>, <code>8088</code>, <code>V30</code>, <code>V20</code></td><td>Runs on <code>P80C86A-2</code>, <code>P80C88A-2</code>, <code>D70116C-8</code>, <code>D70108HCZ-16</code></td></tr>
<tr><td><code>i8086</code></td><td>✅</td><td><code>D8087</code></td><td><code>8086</code>, <code>8088</code></td><td>Runs on <code>P80C86A-2</code>, <code>P80C88A-2</code> with a <code>D8087</code> in maximum mode; the 8087's registers print at each stop, and an empty 8087 socket is detected</td></tr>
<tr><td></td><td>🚧</td><td><code>80C186XL</code></td><td></td><td><code>N80C186XL20</code>, <code>S80C186XL20</code>; PLCC and QFP boards</td></tr>
<tr><td></td><td>🚧</td><td><code>V35</code></td><td><code>V25</code></td><td><code>D70330L-8</code>, <code>D70320GJ-8</code>; PLCC and QFP boards</td></tr>
<tr><td></td><td>🚧</td><td><code>V53</code></td><td></td><td><code>D70236AGC-16</code></td></tr>
<tr><td></td><td>🚧</td><td><code>80C286</code></td><td></td><td><code>N80C286-12</code></td></tr>
<tr><td></td><td>🚧</td><td><code>80386SX</code></td><td></td><td><code>NG80386SX-25</code></td></tr>
<tr><td></td><td>🚧</td><td><code>80486DX4</code></td><td></td><td><code>FC80486DX4-75</code>; 3.3 V core with 5 V-tolerant I/O</td></tr>
<tr><td rowspan="5"><code>i8096</code></td><td rowspan="2"><code>i8096</code></td><td>✅</td><td><code>P8095BH</code></td><td></td><td>16-bit bus; prefetches up to 4 bytes, so stepping uses TRAP</td></tr>
<tr><td>✅</td><td><code>N8097BH</code></td><td></td><td>16-bit bus; INST marks each fetch in the bus trace</td></tr>
<tr><td></td><td>✅</td><td><code>S80C196K</code></td><td><code>S80C196KB</code>, <code>S80C196KC</code></td><td>Runs on <code>S80C196KC20</code>; the KB is told apart at reset but untried</td></tr>
<tr><td><code>i8096</code></td><td>✅</td><td><code>S80296SA</code></td><td></td><td>16-bit bus, 64-Kbyte mode; prefetches up to 12 bytes</td></tr>
<tr><td></td><td>🚧</td><td><code>80C196NP</code></td><td></td><td><code>S80C196NP</code>; shares the S80296SA board, 64-Kbyte mode</td></tr>
<tr><td><code>i960</code></td><td></td><td>🚧</td><td><code>80960SA</code></td><td></td><td><code>N80960SA16</code></td></tr>
<tr><td><code>ins8060</code></td><td><code>ins8060</code></td><td>✅</td><td><code>INS8060</code></td><td></td><td>SC/MP II</td></tr>
<tr><td><code>ins8070</code></td><td><code>ins8070</code></td><td>✅</td><td><code>INS8070</code></td><td></td><td>SC/MP III</td></tr>
<tr><td rowspan="5"><code>mc6800</code></td><td rowspan="5"><code>mc6800</code></td><td>✅</td><td><code>MC6800</code></td><td><code>MB8861</code></td><td></td></tr>
<tr><td>✅</td><td><code>MC6801</code></td><td><code>HD6301</code></td><td></td></tr>
<tr><td>✅</td><td><code>MC6802</code></td><td><code>MB8870</code></td><td></td></tr>
<tr><td>✅</td><td><code>MC68HC11A</code></td><td></td><td></td></tr>
<tr><td>✅</td><td><code>MC68HC11D</code></td><td></td><td></td></tr>
<tr><td rowspan="3"><code>mc6805</code></td><td rowspan="3"><code>mc6805</code></td><td>✅</td><td><code>MC146805E2</code></td><td></td><td></td></tr>
<tr><td>✅</td><td><code>MC68HC05C0</code></td><td></td><td></td></tr>
<tr><td>✅</td><td><code>MC68HC08AZ0</code></td><td></td><td>No NMI pin; stepped by monitoring every bus cycle</td></tr>
<tr><td rowspan="2"><code>mc6809</code></td><td rowspan="2"><code>mc6809</code></td><td>✅</td><td><code>MC6809</code></td><td><code>HD6309</code></td><td></td></tr>
<tr><td>✅</td><td><code>MC6809E</code></td><td><code>HD6309E</code></td><td></td></tr>
<tr><td rowspan="3"><code>mc68hc12</code></td><td rowspan="3"><code>mc68hc12</code></td><td>✅</td><td><code>MC68HC12B</code></td><td></td><td><code>MC68HC912BD32CFU10</code></td></tr>
<tr><td>✅</td><td><code>MC9S12D</code></td><td></td><td><code>MC9S12DG128BCPV</code></td></tr>
<tr><td>✅</td><td><code>MC9S12X</code></td><td></td><td><code>MC9S12XDP512MAG</code></td></tr>
<tr><td><code>mc68hc16</code></td><td><code>mc68hc16</code></td><td>✅</td><td><code>MC68HC16Z</code></td><td></td><td><code>MC68HC16Z1PV16</code></td></tr>
<tr><td rowspan="8"><code>mc68000</code></td><td rowspan="5"><code>mc68000</code></td><td>✅</td><td><code>MC68008P</code></td><td></td><td>20-bit address</td></tr>
<tr><td>✅</td><td><code>MC68008FN</code></td><td></td><td>22-bit address</td></tr>
<tr><td>✅</td><td><code>MC68000P</code></td><td><code>MC68HC000P</code>, <code>MC68010P</code></td><td></td></tr>
<tr><td>✅</td><td><code>HD68000PS</code></td><td><code>HD68HC000PS</code></td><td></td></tr>
<tr><td>✅</td><td><code>MC68000FN</code></td><td><code>MC68HC001FN</code>, <code>MC68010FN</code></td><td>MC68HC001FN run on its 16-bit and 8-bit bus</td></tr>
<tr><td rowspan="3"></td><td>🚧</td><td><code>MC68020</code></td><td></td><td></td></tr>
<tr><td>🚧</td><td><code>MC68030</code></td><td></td><td></td></tr>
<tr><td>🚧</td><td><code>MC68040</code></td><td></td><td>With MC68150 bus sizer</td></tr>
<tr><td><code>mn1610</code></td><td><code>mn1610</code></td><td>✅</td><td><code>MN1613</code></td><td><code>MN1613A</code></td><td>Has floating-point instructions</td></tr>
<tr><td><code>mos6502</code></td><td><code>mos6502</code></td><td>✅</td><td><code>MOS6502</code></td><td><code>G65SC02</code>, <code>R65C02</code>, <code>W65C02S</code>, <code>W65C816S</code></td><td>W65C816S needs a data bus holder for the multiplexed bank address</td></tr>
<tr><td rowspan="2"><code>ns32000</code></td><td rowspan="2"><code>ns32016</code></td><td>🚧</td><td><code>NS32016</code></td><td></td><td><code>NS32016D-10</code>, <code>NS32016N10</code>; debugger drafted, not yet run on a board</td></tr>
<tr><td>🚧</td><td><code>NS32081</code></td><td></td><td>The NS32016 with an <code>NS32081D-10</code> FPU</td></tr>
<tr><td rowspan="2"><code>pdp8</code></td><td rowspan="2"><code>pdp8</code></td><td>✅</td><td><code>IM6100</code></td><td></td><td>Short address-valid window makes tuning hard</td></tr>
<tr><td>✅</td><td><code>HD6120</code></td><td></td><td>Needs no dummy read, so faster than IM6100</td></tr>
<tr><td rowspan="2"><code>pdp11</code></td><td rowspan="2"><code>pdp11</code></td><td>✅</td><td><code>DCT11</code></td><td></td><td>Bit-banged clock</td></tr>
<tr><td>✅</td><td><code>DCJ11</code></td><td></td><td>bit-banged clock, #MISS high</td></tr>
<tr><td rowspan="2"><code>pdp11</code></td><td rowspan="2"></td><td>✅</td><td><code>T-11</code></td><td></td><td><code>DCT11</code></td></tr>
<tr><td>✅</td><td><code>J-11</code></td><td></td><td><code>DCJ11</code></td></tr>
<tr><td><code>scn2650</code></td><td><code>scn2650</code></td><td>✅</td><td><code>SCN2650</code></td><td></td><td></td></tr>
<tr><td rowspan="2"><code>superh</code></td><td rowspan="2"></td><td>🚧</td><td><code>SH-1</code></td><td></td><td><code>HD6417034F20V</code>, <code>HD6437034F20</code></td></tr>
<tr><td>🚧</td><td><code>SH-2</code></td><td></td><td><code>HD6477042F28</code>, <code>HD64F7047F50V</code></td></tr>
<tr><td><code>tlcs90</code></td><td><code>tlcs90</code></td><td>✅</td><td><code>TMP90C802</code></td><td><code>TMP90P802</code></td><td></td></tr>
<tr><td rowspan="4"><code>tlcs900</code></td><td rowspan="4"></td><td>🚧</td><td><code>TLCS-900</code></td><td></td><td><code>TMP96C041AF</code></td></tr>
<tr><td>🚧</td><td><code>TLCS-900/H</code></td><td></td><td><code>TMP95C061BF</code></td></tr>
<tr><td>🚧</td><td><code>TLCS-900/H2</code></td><td></td><td><code>TMP94C251AFG</code></td></tr>
<tr><td>🚧</td><td><code>TLCS-900/L</code></td><td></td><td><code>TMP93CS32FG</code></td></tr>
<tr><td rowspan="4"><code>tms320</code></td><td><code>tms320</code></td><td>✅</td><td><code>TMS320C15</code></td><td></td><td>So few bus signals that instructions are tracked by counting cycles</td></tr>
<tr><td rowspan="3"></td><td>🚧</td><td><code>TMS320C25</code></td><td></td><td><code>TMS320C25FNL</code></td></tr>
<tr><td>🚧</td><td><code>TMS320C51</code></td><td></td><td><code>TMS320C51PQ</code></td></tr>
<tr><td>🚧</td><td><code>TMS320C209</code></td><td></td><td><code>TMS320C209PN</code></td></tr>
<tr><td><code>tms320f</code></td><td></td><td>🚧</td><td><code>TMS320C32</code></td><td></td><td><code>TMS320C32PCM40</code>; floating point</td></tr>
<tr><td><code>tms7000</code></td><td><code>tms7000</code></td><td>✅</td><td><code>TMS7000</code></td><td><code>TMS7001</code>, <code>TMS7001NL4</code>, <code>TMS7002</code>, <code>TMS70C00</code>, <code>TMS70C02</code></td><td>Highly orthogonal instruction set</td></tr>
<tr><td><code>tms370</code></td><td><code>tms370</code></td><td>✅</td><td><code>TMS370Cx5x</code></td><td></td><td>Runs on <code>TMS370C250</code>. Oscillator monitor resets the CPU if the clock looks unstable, so CLKIN runs from a timer</td></tr>
<tr><td rowspan="5"><code>tms9900</code></td><td rowspan="5"><code>tms9900</code></td><td>✅</td><td><code>TMS9900</code></td><td></td><td>Needs a non-overlapping four-phase 12 V clock</td></tr>
<tr><td>✅</td><td><code>TMS9980</code></td><td></td><td></td></tr>
<tr><td>✅</td><td><code>TMS9981</code></td><td></td><td>8-bit bus; registers live in main memory, so cycle counts are high</td></tr>
<tr><td>✅</td><td><code>TMS9995</code></td><td></td><td>Optimised bus, 16-bit internal RAM</td></tr>
<tr><td>✅</td><td><code>TMS99105</code></td><td><code>TMS99110</code></td><td>A TMS99110 is recognised by its Macrostore ROM</td></tr>
<tr><td rowspan="2"><code>z8</code></td><td rowspan="2"><code>z8</code></td><td>✅</td><td><code>Z86C91</code></td><td></td><td></td></tr>
<tr><td>✅</td><td><code>Z88C00</code></td><td></td><td>Super8; differs from Z86C91 only in clock phase</td></tr>
<tr><td rowspan="4"><code>z80</code></td><td rowspan="4"><code>z80</code></td><td>✅</td><td><code>Z80</code></td><td></td><td></td></tr>
<tr><td>✅</td><td><code>NSC800</code></td><td></td><td>Multiplexed bus held across refresh cycles</td></tr>
<tr><td>✅</td><td><code>KL5C80A12</code></td><td></td><td>Improved bus, runs zero-wait so <code>READY</code> is unusable</td></tr>
<tr><td>🚧</td><td><code>KL5C8400</code></td><td></td><td><code>KL5C8400C</code>; Z80 or KC80 mode chosen by <code>CNFG</code></td></tr>
<tr><td rowspan="2"><code>z180</code></td><td rowspan="2"><code>z80</code></td><td>✅</td><td><code>Z180</code></td><td></td><td>PLCC and QFP boards</td></tr>
<tr><td>✅</td><td><code>HD64180S</code></td><td></td><td>Hitachi original of the Z180</td></tr>
<tr><td><code>z280</code></td><td><code>z280</code></td><td>✅</td><td><code>Z280</code></td><td></td><td><code>Z8028012VSC</code></td></tr>
<tr><td><code>z380</code></td><td><code>z380</code></td><td>✅</td><td><code>Z380</code></td><td></td><td><code>Z8038018FSC</code></td></tr>
<tr><td rowspan="2"><code>z8000</code></td><td rowspan="2"><code>z8000</code></td><td>✅</td><td><code>Z8001</code></td><td></td><td>Segmented samples; runs on <code>Z16C0110PSC</code></td></tr>
<tr><td>✅</td><td><code>Z8002</code></td><td></td><td>Runs on <code>Z16C0210PSC</code></td></tr>
</tbody>
</table>

## Coprocessors

Floating-point and support chips collected alongside the CPUs:

| Coprocessor | Role | Pairs with |
|---|---|---|
| `8087` | FPU | `8086` / `8088` |
| `80C187` | FPU | `80C186XL` |
| `80287XL` | FPU | `80C286` |
| `80387SX` | FPU | `80386SX` |
| `MC68881` | FPU | `MC68020`, `MC68030` |
| `MC68882` | FPU | `MC68020`, `MC68030` |
| `NS32081` | FPU | `NS32016` |
| `MC68150` | Dynamic bus sizer | `MC68040`, to run it on a 16-bit bus |

## The limits

The base board supplies 5 V and at most a 16-bit data bus, which sets the practical ceiling.
Parts up to the MC68030 and 80386 fit within it; the MC68040 and 80486 need help — an
`MC68150` bus sizer in the 68k case, and in the Intel case an `i486DX4`, whose core runs at
3.3 V with 5 V-tolerant I/O and which can size its own bus.

The 5 V rail is a hard limit, not just a convention, and it is why the 3.3 V `MC68040FE25V`
in the inventory is not listed above at all. Bringing the low-voltage parts into range —
Toshiba's `TMP92CM22` and `TMP91C829`, most of the SuperH line, and that MC68040 — needs a
second base board without the level shifters. See
[A 3.3 V base board](3v3-base.md).

## Comparing CPUs

Every target gets the same [Mandelbrot program](samples.md) ported to its assembly language,
which makes it a rough cross-architecture benchmark. Chips with hardware multiply and divide
(TMS9995, TMS99105, MC68HC08AZ0, P8095BH, TMS370) finish dramatically faster than those
without (MCS-48, CDP1802).
