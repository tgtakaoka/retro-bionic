# CPUs

The processors this project runs, and those it plans to.

| | Meaning |
|---|---|
| ✅ | Supported. |
| 🚧 | Planned. |

**Architecture** is the name that [libasm](https://github.com/tgtakaoka/libasm), the
project's assembler and disassembler, uses. It already covers the planned ones, which still
need a board or a driver. **CPUs** are part numbers, with the CPU's name in **Notes** where
the number doesn't show it.

The boards that boot an operating system from the SD card are listed in
[operating-systems.md](operating-systems.md).

## All targets

<table>
<thead>
<tr><th>Architecture</th><th></th><th width="400">CPUs</th><th>Notes</th></tr>
</thead>
<tbody>
<tr><td><code>am29000</code></td><td>🚧</td><td><code>AM29205-16KC</code></td><td></td></tr>
<tr><td rowspan="3"><code>c166</code></td><td>🚧</td><td><code>SAB-80C166-M-T3</code></td><td></td></tr>
<tr><td>🚧</td><td><code>SAB-C167CR-LM</code></td><td></td></tr>
<tr><td>🚧</td><td><code>SAK-XC164CS-16F20F</code></td><td>C166SV2</td></tr>
<tr><td><code>cdp1802</code></td><td>✅</td><td><code>CDP1802, CDP1804A</code></td><td></td></tr>
<tr><td><code>cp1600</code></td><td>✅</td><td><code>CP1610</code></td><td></td></tr>
<tr><td><code>f3850</code></td><td>✅</td><td><code>F3850</code></td><td>Fairchild F8</td></tr>
<tr><td rowspan="4"><code>h8300</code></td><td>🚧</td><td><code>HD6413238F10</code></td><td>H8/300</td></tr>
<tr><td>🚧</td><td><code>HD6413002F16, HD6433048F16</code></td><td>H8/300H</td></tr>
<tr><td>🚧</td><td><code>HD64F2148FA20V</code></td><td>H8S/2000</td></tr>
<tr><td>🚧</td><td><code>HD64F2633F25V</code></td><td>H8S/2600</td></tr>
<tr><td rowspan="2"><code>h8500</code></td><td>✅</td><td><code>HD6415108F10</code></td><td>H8/510</td></tr>
<tr><td>✅</td><td><code>HD6435368TFW35</code></td><td>H8/536</td></tr>
<tr><td><code>h16</code></td><td>✅</td><td><code>HD641016CP10</code></td><td>H16</td></tr>
<tr><td><code>i8048</code></td><td>✅</td><td><code>P8048, P8039, MSM80C39</code></td><td>MCS-48</td></tr>
<tr><td><code>i8051</code></td><td>✅</td><td><code>P8051, P80C51, P80C52</code></td><td>MCS-51</td></tr>
<tr><td rowspan="3"><code>i8080</code></td><td>✅</td><td><code>P8080</code></td><td>MCS-80</td></tr>
<tr><td>✅</td><td><code>P8085</code></td><td>MCS-85</td></tr>
<tr><td>✅</td><td><code>D70108HCZ-16, D70116C-8</code></td><td>V20 and V30 in 8080 emulation mode</td></tr>
<tr><td rowspan="11"><code>i8086</code></td><td>✅</td><td><code>P80C86A-2, P80C88A-2</code></td><td>Alone or with a D8087</td></tr>
<tr><td>✅</td><td><code>S80C186XL20</code></td><td></td></tr>
<tr><td>🚧</td><td><code>N80C186XL20</code></td><td></td></tr>
<tr><td>✅</td><td><code>D70108HCZ-16</code></td><td>V20</td></tr>
<tr><td>✅</td><td><code>D70116C-8</code></td><td>V30</td></tr>
<tr><td>🚧</td><td><code>D70236AGD-20</code></td><td>V53</td></tr>
<tr><td>🚧</td><td><code>D70320GJ-8</code></td><td>V25</td></tr>
<tr><td>🚧</td><td><code>D70330L-8</code></td><td>V35</td></tr>
<tr><td>🚧</td><td><code>N80C286-12</code></td><td></td></tr>
<tr><td>🚧</td><td><code>NG80386SX-25</code></td><td></td></tr>
<tr><td>🚧</td><td><code>FC80486DX4-75</code></td><td></td></tr>
<tr><td rowspan="4"><code>i8096</code></td><td>✅</td><td><code>P8095BH, N8097BH</code></td><td>MCS-96</td></tr>
<tr><td>✅</td><td><code>S80C196KB, S80C196KC20</code></td><td>MCS-96</td></tr>
<tr><td>🚧</td><td><code>S80C196NP</code></td><td>MCS-96</td></tr>
<tr><td>✅</td><td><code>S80296SA</code></td><td>MCS-296</td></tr>
<tr><td><code>i960</code></td><td>🚧</td><td><code>N80960SA16</code></td><td></td></tr>
<tr><td><code>ins8060</code></td><td>✅</td><td><code>INS8060</code></td><td>SC/MP II</td></tr>
<tr><td><code>ins8070</code></td><td>✅</td><td><code>INS8070</code></td><td>SC/MP III</td></tr>
<tr><td rowspan="4"><code>mc6800</code></td><td>✅</td><td><code>MC6800, MB8861</code></td><td></td></tr>
<tr><td>✅</td><td><code>MC6801, HD6301</code></td><td></td></tr>
<tr><td>✅</td><td><code>MC6802, MB8870</code></td><td></td></tr>
<tr><td>✅</td><td><code>MC68HC11A, MC68HC11D</code></td><td></td></tr>
<tr><td rowspan="3"><code>mc6805</code></td><td>✅</td><td><code>MC146805E2</code></td><td></td></tr>
<tr><td>✅</td><td><code>MC68HC05C0</code></td><td></td></tr>
<tr><td>✅</td><td><code>MC68HC08AZ0</code></td><td></td></tr>
<tr><td rowspan="2"><code>mc6809</code></td><td>✅</td><td><code>MC6809, HD6309</code></td><td></td></tr>
<tr><td>✅</td><td><code>MC6809E, HD6309E</code></td><td></td></tr>
<tr><td rowspan="3"><code>mc68hc12</code></td><td>✅</td><td><code>MC68HC912BD32CFU10</code></td><td>MC68HC12</td></tr>
<tr><td>✅</td><td><code>MC9S12DG128BCPV</code></td><td>HCS12</td></tr>
<tr><td>✅</td><td><code>MC9S12XDP512CAG</code></td><td>HCS12X</td></tr>
<tr><td><code>mc68hc16</code></td><td>✅</td><td><code>MC68HC16Z1PV16</code></td><td></td></tr>
<tr><td rowspan="7"><code>mc68000</code></td><td>✅</td><td><code>MC68000P, MC68000FN, MC68HC000P, HD68000PS, HD68HC000PS</code></td><td></td></tr>
<tr><td>✅</td><td><code>MC68008P, MC68008FN</code></td><td></td></tr>
<tr><td>✅</td><td><code>MC68HC001FN</code></td><td></td></tr>
<tr><td>✅</td><td><code>MC68010P, MC68010FN</code></td><td></td></tr>
<tr><td>🚧</td><td><code>MC68020</code></td><td></td></tr>
<tr><td>🚧</td><td><code>MC68030</code></td><td></td></tr>
<tr><td>🚧</td><td><code>MC68040</code></td><td>With an MC68150 bus sizer</td></tr>
<tr><td><code>mn1610</code></td><td>✅</td><td><code>MN1613, MN1613A</code></td><td></td></tr>
<tr><td rowspan="2"><code>mos6502</code></td><td>✅</td><td><code>MOS6502, G65SC02, R65C02, W65C02S</code></td><td></td></tr>
<tr><td>✅</td><td><code>W65C816S</code></td><td></td></tr>
<tr><td><code>ns32000</code></td><td>✅</td><td><code>NS32016D-10, NS32016N-10</code></td><td>Alone or with an NS32081</td></tr>
<tr><td rowspan="2"><code>pdp8</code></td><td>✅</td><td><code>IM6100</code></td><td></td></tr>
<tr><td>✅</td><td><code>HD6120</code></td><td></td></tr>
<tr><td rowspan="2"><code>pdp11</code></td><td>✅</td><td><code>DCT11</code></td><td>T-11</td></tr>
<tr><td>✅</td><td><code>DCJ11</code></td><td>J-11</td></tr>
<tr><td><code>scn2650</code></td><td>✅</td><td><code>SCN2650</code></td><td></td></tr>
<tr><td rowspan="2"><code>superh</code></td><td>🚧</td><td><code>HD6417034F20V, HD6437034F20</code></td><td>SH-1</td></tr>
<tr><td>🚧</td><td><code>HD6477042F28, HD64F7047F50V</code></td><td>SH-2</td></tr>
<tr><td><code>tlcs90</code></td><td>✅</td><td><code>TMP90C802, TMP90P802</code></td><td></td></tr>
<tr><td rowspan="5"><code>tlcs900</code></td><td>🚧</td><td><code>TMP96C041AF</code></td><td>TLCS-900</td></tr>
<tr><td>🚧</td><td><code>TMP93CS32FG</code></td><td>TLCS-900/L</td></tr>
<tr><td>🚧</td><td><code>TMP91C829F</code></td><td>TLCS-900/L1</td></tr>
<tr><td>🚧</td><td><code>TMP95C061BF</code></td><td>TLCS-900/H</td></tr>
<tr><td>🚧</td><td><code>TMP94C251AFG</code></td><td>TLCS-900/H2</td></tr>
<tr><td rowspan="4"><code>tms320</code></td><td>✅</td><td><code>TMS320C15</code></td><td></td></tr>
<tr><td>🚧</td><td><code>TMS320C25FNL</code></td><td></td></tr>
<tr><td>🚧</td><td><code>TMS320C209PN</code></td><td></td></tr>
<tr><td>🚧</td><td><code>TMS320C51PQ</code></td><td></td></tr>
<tr><td><code>tms320f</code></td><td>🚧</td><td><code>TMS320C32PCM40</code></td><td></td></tr>
<tr><td><code>tms7000</code></td><td>✅</td><td><code>TMS7000, TMS7001, TMS7001NL4, TMS7002, TMS70C00, TMS70C02</code></td><td></td></tr>
<tr><td><code>tms370</code></td><td>✅</td><td><code>TMS370C250</code></td><td></td></tr>
<tr><td rowspan="4"><code>tms9900</code></td><td>✅</td><td><code>TMS9900</code></td><td></td></tr>
<tr><td>✅</td><td><code>TMS9980, TMS9981</code></td><td>8-bit data bus</td></tr>
<tr><td>✅</td><td><code>TMS9995</code></td><td></td></tr>
<tr><td>✅</td><td><code>TMS99105, TMS99110</code></td><td></td></tr>
<tr><td><code>v850</code></td><td>🚧</td><td><code>D703100GJ-33</code></td><td>V850E/MS1</td></tr>
<tr><td rowspan="2"><code>z8</code></td><td>✅</td><td><code>Z86C91</code></td><td></td></tr>
<tr><td>✅</td><td><code>Z88C00</code></td><td>Super8</td></tr>
<tr><td rowspan="4"><code>z80</code></td><td>✅</td><td><code>Z80</code></td><td></td></tr>
<tr><td>✅</td><td><code>NSC800</code></td><td></td></tr>
<tr><td>✅</td><td><code>KL5C80A12</code></td><td>KC82</td></tr>
<tr><td>🚧</td><td><code>KL5C8400C</code></td><td>KC80</td></tr>
<tr><td rowspan="2"><code>z180</code></td><td>✅</td><td><code>Z180</code></td><td></td></tr>
<tr><td>✅</td><td><code>HD64180S</code></td><td>Original Z180</td></tr>
<tr><td><code>z280</code></td><td>✅</td><td><code>Z8028012VSC</code></td><td></td></tr>
<tr><td><code>z380</code></td><td>✅</td><td><code>Z8038018FSC</code></td><td></td></tr>
<tr><td rowspan="2"><code>z8000</code></td><td>✅</td><td><code>Z0800110PSC, Z16C0110PSC</code></td><td>Z8001</td></tr>
<tr><td>✅</td><td><code>Z0800210PSC, Z16C0210PSC</code></td><td>Z8002</td></tr>
</tbody>
</table>

## Coprocessors

Chips that work beside a CPU. The `D8087` and `NS32081` are supported, and the others
planned:

| Coprocessor | Role | Pairs with |
|---|---|---|
| `D8087` | FPU | `P80C86A-2, P80C88A-2` |
| `N80C187` | FPU | `N80C186XL20` |
| `N80287XL` | FPU | `N80C286-12` |
| `N80387SX` | FPU | `NG80386SX-25` |
| `MC68881` | FPU | `MC68020, MC68030` |
| `MC68882` | FPU | `MC68020, MC68030` |
| `NS32081` | FPU | `NS32016` |
| `MC68150` | Dynamic bus sizer | `MC68040` on a 16-bit bus |

## The limits

The base board supplies 5 V and has a 16-bit data bus. CPUs up to the MC68030 and 80386SX
fit that. The MC68040 has a 32-bit bus and needs an `MC68150` bus sizer, and the `i486DX4`
runs at 3.3 V but takes 5 V signals. CPUs that take only 3.3 V need
[another base board](3v3-base.md).

To see the supported ones at work, [play their demos](mandelbrot.md).
