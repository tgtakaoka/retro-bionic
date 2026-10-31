# Hardware

Two boards make a working system — a base and a CPU adapter. Only the adapter changes when
you swap processors. A third board, the mezzanine, is a bench aid used while bringing a new
CPU up; a finished adapter does not need it.

![Bionic base board](images/bionic-base.jpg)

## 1. Base — `schematics/base/`

*BionicBase Teensy 4.1*, the constant part of the system.

| Part | Purpose |
|---|---|
| Teensy 4.1 (MIMXRT1062DVJ6A) | Cortex-M7 at 600 MHz — generates the clock and drives every bus cycle |
| 5 × TXS0108EPW | Bidirectional 3.3 V ↔ 5 V level shifting, 8 bits each |
| 2 × SN74ACT1071DR | Holds the data bus value between cycles, until the CPU drives it |
| 48-pin ZIF socket | Accepts the mezzanine or a CPU adapter |
| HALT/RUN switch | Interrupt-driven break into a running program (`PIN_USRSW`, pin 24) |
| Power indicator LED | Sits beside the ZIF socket lever, where you cannot miss it |
| USB 2.0 Serial/PD | Power and the three serial ports |

> **The power indicator LED is placed next to the ZIF socket lever deliberately.** While it is
> lit the socket is live. Never work the lever, and never insert or remove an adapter, until
> it goes out — hot insertion is what the placement exists to prevent.

The bus holders are not a workaround for one awkward part — every target depends on them.
When the controller answers a read it drives the emulated value onto the data bus and then
lets go, and the `SN74ACT1071` holds that value there while the bus turns around, until the
CPU overwrites it on the next bus cycle. On CPUs that multiplex address and data onto the
same pins the turnaround window is far too short to flip the controller's pin direction in
software at all, so there the holders are not merely convenient but the only way the bus
keeps its value.

The Teensy's own USB port carries the debugger console. The second USB serial port is the
**software HALT** and the log output, the third a target's network line, SLIP or NitrOS-9's
DriveWire — see [build.md](build.md).

## 2. CPU adapter — 84 boards

One board per processor, and usually almost empty: the CPU, its identity EEPROM, a power
indicator LED, decoupling, and two 48-pin connectors down to the base. Everything else is the base
board's job.

> **The LED on the adapter is a power indicator.** While it is lit the board is live. Do not
> touch the ZIF socket — and do not insert or remove an adapter — until it goes out.

Two things push parts back onto the adapter:

- **Power.** Boards needing rails other than 5 V generate them on the adapter, from
  `dcdc*.kicad_sch` sheets (`dcdc+12v`, `dcdc-5v`, ...) beside the board's own schematic.
  [Awkward chips](#awkward-chips) lists which parts, and what else they demand.
- **Address width.** CPUs with a large address space carry an **address bus multiplexer**,
  so more address lines than the connector has can be presented in groups. The TMS9900
  board below uses a pair of `74ACT157` for exactly this; the Z380 board steps four
  `74HCS153` through all 32 address lines on eight connector pins.

Some processors get two boards for two packages — `z180` exists as `bionic-z180f` (QFP) and
`bionic-z180v` (PLCC), with separate gerber sets.

![BionicTMS9900 adapter board and the TMS9900NL it carries](images/bionic-tms9900.jpg)

Above: the BionicTMS9900 board and its 64-pin TMS9900NL. Almost everything on the board
exists to feed that one chip — the `11AA010` identity EEPROM, two `74ACT157` multiplexers, a
`74ACT164`, and the regulator and DC-DC parts that produce the rails and the
non-overlapping four-phase clock it needs.

Every board has a rendered PDF schematic next to its KiCad project, e.g.
[`schematics/mc6809/bionic-mc6809.pdf`](../schematics/mc6809/bionic-mc6809.pdf).

## 3. Mezzanine — `schematics/mezzanine/`

A prototyping board, not a required layer. It carries a CPU socket, two 74AHCT157
multiplexers, an 11AA010 identity EEPROM and a power indicator LED, and is used to bring a
new processor up on the bench before its own adapter is designed. Finished adapters plug
straight into the base.

> **The LED on the mezzanine is a power indicator**, same as on an adapter. While it is lit
> the board is live. Do not touch the ZIF socket, or the CPU in its socket, until it goes
> out.

![Bionic mezzanine board with a Zilog CPU in its socket](images/bionic-mezzanine.jpg)

Above, mid bring-up with a Zilog `Z0800210PSC` in the socket. Every one of the 48 connector
signals is broken out to a labelled header — `P10`–`P17`, `P20`–`P27`, `P30`–`P37`,
`P40`–`P47`, `P50`–`P57` — alongside the multiplexer inputs and outputs, so a new CPU can be
wired up by hand and probed before its adapter is laid out.

## Signal naming

The 48 lines crossing the connector are named `P10`–`P17`, `P20`–`P27`, `P30`–`P37`,
`P40`–`P47`, `P50`–`P57`. What each carries depends on the CPU's bus style, which is why
[`pinout/bionic_connector.toml`](../pinout/bionic_connector.toml) has one column per style —
8-bit multiplexed, 8-bit with 16-bit address, 16-bit multiplexed, 16-bit data:

```toml
name = "Bionic Connector"
dip = 48
#          AD8,  D8, AD16, D16
#          A16, A16,  A20, A12
 2 = "P10, AD0,  D0, AD00, D00"
23 = "P53, #RESET"
26 = "P57, #USR_LED"
27 = "P56, #USR_SW"
32 = "P46, CLOCK"
```

Each CPU board then maps its own pinout onto those names in a `*_bionic.toml` file:

```toml
name = "MC6809"
title = "MC6809/HD6309"
dip = 40
 2 = "P51, #NMI"
 8 = "P20, A0"
16 = "P30, A8"
24 = "P17, D7"
32 = "P41, R/#W"
34 = "P47, E"
37 = "P53, #RESET"
```

## Clocking the CPU

The Teensy is the CPU's oscillator, driving its clock input in one of two ways.

- **Bit-banged** — the firmware toggles the clock pin itself, one edge at a time,
  sampling and driving the bus between edges. The CPU advances only when the Teensy
  clocks it, so a bus cycle lasts as long as the Teensy needs to serve it. A static
  CPU is parked by not clocking it; a dynamic one is kept clocked while a wait input
  or an injected jump-to-self holds it in place.
- **From a timer** — a FlexPWM output of the i.MX RT1062 drives the clock pin at a fixed
  rate, whatever the firmware is doing, so the CPU runs its internal cycles at that rate.
  The firmware follows the bus by the CPU's strobes or clock output, and holds each bus
  cycle with the CPU's wait input until it has served it. The CPU is parked the same
  way, or by withholding its bus grant (the INS8060's and INS8070's `#ENIN`). This needs the clock input on a FlexPWM pin (`P46`, `P47`, the P8080's `P53`, or the P8085's and NSC800's `P50`) and a wait input
  that can hold a cycle indefinitely. It is the only choice for a CPU with a minimum
  clock rate, an oscillator monitor or a PLL.

These boards run from a timer:

| CPU | Clock input | Cycle held by | Default rate |
|---|---|---|---|
| TMS9980, TMS9981 | `P46`, CKIN | `P54`, READY | 10 MHz |
| MC68HC16Z1 | `P47`, EXTAL | `P45`, `#DSACK1` | 10 MHz |
| TMS370Cx5x | `P46`, CLKIN | `P54`, `#WAIT` | 18.75 MHz |
| SCN2650 | `P46`, CLOCK | `P55`, `#OPACK` | 1.25 MHz |
| CP1610 | `P46`, PHI1; `P47`, PHI2 | `P54`, BDRDY | 2 MHz |
| INS8060, INS8070 | `P46`, XIN | `P52`, `#HOLD` | 4.05 MHz |
| P8085 | `P50`, X1 | `P52`, READY | 10 MHz |
| P8080 | `P53`, PHI1; `P47`, PHI2 | `P54`, READY | 2.59 MHz |
| Z8018008, Z8018010 | `P47`, EXTAL | `P52`, `#WAIT` | 16.67 MHz |
| HD64180S | `P47`, EXTAL | `P52`, `#WAIT` | 18.75 MHz |
| NSC800 | `P50`, XIN | `P52`, `#WAIT` | 8.33 MHz |
| KL5C80A12 | `P47`, XIN | `P52`, ERDY | 18.75 MHz |
| P8086, D8087 | `P47`, CLK | `P52`, READY | 6 MHz |
| S80C186XL20 | `P47`, X1 | `P52`, ARDY | 12.5 MHz |
| HD641016 | `P47`, EXTAL | `P54`, `#WAIT` | 10 MHz |
| HD6413238F | `P47`, EXTAL | `P52`, `#WAIT` | 4 MHz |
| H8/510, H8/536 | `P47`, EXTAL | `P52`, `#WAIT` | 18.75 MHz |
| MC68008 | `P47`, CLK | `P44`, `#DTACK` | 10 MHz |
| MC68000, MC68010 | `P47`, CLK | `P44`, `#DTACK` | 10 MHz |
| NS32016 | `P46`, CLK | `P52`, RDY | 10 MHz |

The P8080's two phases come from the two outputs of one FlexPWM submodule (board rev 3),
and in a run its plain memory reads take no wait state. The Z180's internal
I/O cycles ignore `#WAIT`, so the firmware leaves them unheld, as it does the 80C186's
Peripheral Control Block accesses, which ignore ARDY. The KL5C80A12 honours ERDY
only in the wait states SCR1 inserts, so it keeps one for memory and two for I/O.

The `K` command changes the rate at run time (see
[debugger.md](debugger.md#commands)).

## A FlexIO bus engine (planned)

Not built. A free-running clock leaves the firmware to catch every strobe by polling GPIO,
and a multiplexed bus gives it too little time: on the P8085 at a 10 MHz X1, ALE comes
90 ns after a held strobe ends and lasts 110 ns, which a polled Teensy misses, so its
zero-wait reads work only at 6 MHz. FlexIO3 of the i.MX RT1062 can take the bus over in
hardware for the 16- and 32-bit multiplexed-bus CPUs to come.

- `P10`–`P27` are FlexIO3 D0–D15 in bus order. One parallel-receive shifter, 16 bits wide
  from FlexIO3 pin 0, latches the whole address on the address strobe; a transmit shifter
  drives read data, enabled by the read strobe; a receive shifter captures write data on
  the write strobe. The firmware only reads and writes shift buffers.
- A pad feeds GPIO or FlexIO, never both, so FlexIO3 owns `P10`–`P27`, and a strobe the
  firmware also polls needs a second pad for FlexIO3.

So each multiplexed-bus board is mapped for it before the schematic:

- AD on `P10`–`P27`.
- The address strobe (ALE, `#ADS`, AS) keeps its GPIO pad, for polling and holding the
  cycle, and gets a copy on a FlexIO3 pad, `P34`–`P37`.
- The read and write strobes get copies on the remaining FlexIO3 pads (`P34`–`P37`, `P56`,
  `P57`).

MCS-96 (8096, 80C196, 80296) is the best first target, but its boards have ALE on `P40`,
which has no FlexIO3, so it needs a board revision. A P8085 revision could prove the engine
at 8 bits: HLDA moves from `P36` to the unconnected `P33`, and `P36` takes a copy of ALE.

## Board identification

Every adapter carries a Microchip **11AA010** UNI/O serial EEPROM holding a 16-byte name.
At boot the firmware bit-bangs the UNI/O protocol on pin 34 (`PIN_ID`), reads the string,
and instantiates the matching target — this is why one firmware image serves all 67 targets.
Holding the user switch low during reset forces the null target instead. The `W` command
writes a new identity string.

## Awkward chips

The bus-cycle timing diagrams at the top of each `debugger/*/pins_*.cpp` are the real
documentation for how a given CPU is driven. A few examples of what made them hard:

- **TMS9900** (`schematics/tms9900/`) — a non-overlapping four-phase 12 V clock had to be
  generated before anything worked at all, on top of the +12 V and −5 V rails it needs.
- **TMS9980** (`schematics/tms9980/`) and **TMS9981** (`schematics/tms9981/`) — the same
  family and the same appetite for rails: +12 V and −5 V for the TMS9980, +12 V for the
  TMS9981.
- **P8080** (`schematics/p8080/`) — non-overlapping two-phase 12 V clocks, generated on the
  adapter alongside the +12 V and −5 V rails the part needs.
- **F3850** (`schematics/f3850/`) — +12 V alongside the 5 V rail.
- **CP1610** (`schematics/cp1610/`) — +11 V and −2.2 V rails, and a non-overlapping two-phase +11 V clock.
- **W65C816S** — a multiplexed address/data bus: in native mode the bank address appears on
  the data bus, colliding with read data, and the turnaround is one of the windows too short
  to drive in software, so it depends on the data bus holders.
- **HD6120** — during IOT sample times the CPU holds `C0`, `C1` and `SKIP` high itself, with
  a specified hold current (I<sub>OSS</sub>) of 1.6 mA to 10 mA, so a device answering an IOT
  has to sink milliamps to pull one low. The base board's `TXS0108E` level shifters manage
  620 µA of I<sub>OL</sub> at 4.5 V — the 50–70 Ω output quoted for them is a one-shot edge
  accelerator, not DC drive — so the adapter drives those three lines itself, through an
  open-collector `74LS05` (`schematics/hd6120/`, U3).
- **NSC800** — a multiplexed address/data bus too, with the low address byte sharing the
  data lines, so it leans on the holders for the same reason; the instruction is also held
  until the adjacent refresh cycle.
- **P8051** — the delay from clock edge to control signal is about 50 ns, roughly half a
  cycle at the target speed, and the external clock phase differs between HMOS and CMOS parts.
- **TMS370Cx5x** — an on-chip oscillator monitor decides a software-generated clock is
  unstable and resets the CPU, so CLKIN runs from a timer (see
  [Clocking the CPU](#clocking-the-cpu)).
- **P8095BH** — prefetches up to four bytes whenever the bus is free, and DIP-48 exposes
  neither NMI nor an instruction-fetch signal, so single-stepping uses TRAP instructions and
  the bus trace is reconstructed by pattern matching.
- **MC68HC08AZ0** — minimal control signals, no NMI, and instruction prefetch; every bus
  cycle is monitored to keep track.
- **Z380** (`schematics/z380/`) — a 32-bit address on eight connector pins, read through
  four `74HCS153` muxes; `#M1` marks no opcode fetch, and code comes through a prefetch
  queue of aligned words, so backtraces walk the fetch stream.

## A 3.3 V base board

The 5 V rail is what keeps every low-voltage part in the inventory out of reach. A planned
second base board would run its CPU side at 3.3 V, keeping the `TXS0108E`s as buffers,
keyed so neither family can reach the wrong base — see [3v3-base.md](3v3-base.md).

## Manufacturing

Boards are designed in KiCad 9 or 10 and manufactured at JLCPCB as 2- and 4-layer PCBs. Gerbers
are committed next to each project, so any board here can be ordered as-is.
