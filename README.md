[![License](https://img.shields.io/badge/License-Apache%202.0-blue.svg)](LICENSE.md)
[![PlatformIO CI](https://github.com/tgtakaoka/retro-bionic/actions/workflows/platformio-ci.yml/badge.svg)](https://github.com/tgtakaoka/retro-bionic/actions/workflows/platformio-ci.yml)
[![Targets](https://img.shields.io/badge/CPU%20targets-97-orange.svg)](docs/supported-cpus.md)
[![Boards](https://img.shields.io/badge/KiCad%20boards-86-green.svg)](schematics)

<div align="center">

# retro-bionic

**Real vintage CPUs, alive again on your desk.**

![Bionic CPU boards](docs/images/bionic-boards.jpg)

</div>

## Contents

- [CPUs](docs/supported-cpus.md): every CPU it runs, and those planned
- [Hardware](docs/hardware.md): the base board, the target boards, and what is on them
- [Debugger](docs/debugger.md): what it can do, command by command
- [Samples](docs/samples.md): the programs for each CPU, and the floating-point libraries
- [Operating systems](docs/operating-systems.md): CP/M, MS-DOS, Minix, NitrOS-9, Unix and NetBSD
- [Networking](docs/networking.md): how those systems reach the network, and each other
- [Mandelbrot](docs/mandelbrot.md): the same picture drawn by every CPU
- [Build](docs/build.md): the firmware, and connecting to it
- [Development guide](docs/development-style.md): how it is put together, and how to change it

## What it is

A CPU from the 1970s or 80s does nothing on its own. It needs a clock, memory, a serial
port, and often strange voltages, and the computers that gave it those are mostly gone.

**retro-bionic** is a new body for such a chip. A small modern board, the
[Teensy 4.1](https://www.pjrc.com/store/teensy41.html), plays the whole computer around it:
the clock, the memory, the serial port and the disks. The CPU can't tell the difference, and
runs its own programs as it did when it was new. **It is the genuine chip, not an
emulation.**

Because the Teensy sees everything the CPU does, it is also a debugger. You can stop a Z80,
a 6502 or a PDP-11, run it one instruction at a time, and watch each read and write on its
pins, on chips that never had a debug port.

## How it works

<div align="center">
<img src="docs/images/architecture.svg" alt="Bionic hardware architecture" width="900">
</div>

A CPU runs by asking for things: it puts an address on its pins, and expects the memory to
answer. Here the Teensy answers. It gives the CPU its clock, sees the address, and supplies
the byte from its own memory, or takes the byte the CPU writes. To the CPU this is an
ordinary computer. To you it is a terminal over USB.

## Hardware

### Base board

![Bionic base board](docs/images/bionic-base.jpg)

One base board serves every CPU. It holds the Teensy, the level shifters between its 3.3 V
and the CPU's 5 V, and a 48-pin socket with a lever, which takes a target board.

### Target board

![BionicTMS9900 target board and the TMS9900NL it carries](docs/images/bionic-tms9900.jpg)

Each kind of CPU has a small target board, with the few parts that chip needs. A memory chip
on it holds the board's name, so the Teensy knows which CPU you plugged in. There are
[86 of them](schematics), and all are open: KiCad projects, with files ready for a PCB maker.

[More about the hardware](docs/hardware.md)

## Debugger

- **CPU**: reset it, and read and change its registers.
- **Execution**: single-step, run, and stop at breakpoints, with every bus cycle shown.
- **Memory**: look at it, change it, and see it disassembled.
- **Loading**: send a program from your PC, or load it from the SD card.
- **Devices**: serial ports, disks and timers of the time, emulated.

[All the commands](docs/debugger.md)

## Supported CPUs

97 CPUs, coprocessors included, from 8-bit microcontrollers to the 68000:

| Vendor | Architectures |
| --- | --- |
| Motorola | 6800, 6805, 6809, 68HC12, 68HC16, 68000 |
| MOS Technology | 6502 |
| Zilog | Z80, Z180, Z280, Z380, Z8000, Z8 |
| Intel | MCS-48, MCS-51, MCS-80/85, x86, MCS-96 |
| Texas Instruments | TMS9900, TMS7000, TMS370, TMS320 |
| DEC | PDP-8, PDP-11 |
| National | SC/MP II, SC/MP III, NS32000 |
| Hitachi | H16, H8/300, H8/500 |
| RCA | COSMAC |
| Fairchild | F8 |
| Signetics | 2650 |
| Toshiba | TLCS-90 |
| Panafacom | MN1610 |
| General Instrument | CP1600 |

[The full list](docs/supported-cpus.md) has every chip, and those on the way.

## Operating systems

With disk images on the SD card, a board boots the systems its CPU ran in its day: CP/M on
the 8080 and Z80, MS-DOS and Minix on the 8086, NitrOS-9 on the 6809, Unix on the PDP-11,
NetBSD on the NS32016 [and more](docs/operating-systems.md). Some even
[go online](docs/networking.md).

## See it run

Each demo plays in your browser. The same program draws a Mandelbrot set on every CPU, in
the CPU's own assembly language:

[Zilog Z80](https://tgtakaoka.github.io/retro-bionic/play.html?cast=samples/z80/mandelbrot.cast&lst=samples/z80/mandelbrot.lst) ·
[MOS 6502](https://tgtakaoka.github.io/retro-bionic/play.html?cast=samples/mos6502/mandelbrot.cast&lst=samples/mos6502/mandelbrot.lst) ·
[Intel 8080](https://tgtakaoka.github.io/retro-bionic/play.html?cast=samples/i8080/mandelbrot.cast&lst=samples/i8080/mandelbrot.lst) ·
[Motorola MC6809](https://tgtakaoka.github.io/retro-bionic/play.html?cast=samples/mc6809/mandelbrot.cast&lst=samples/mc6809/mandelbrot.lst) ·
[RCA CDP1802](https://tgtakaoka.github.io/retro-bionic/play.html?cast=samples/cdp1802/mandelbrot.cast&lst=samples/cdp1802/mandelbrot.lst) ·
[Intersil IM6100, a PDP-8 on a chip](https://tgtakaoka.github.io/retro-bionic/play.html?cast=samples/pdp8/mandelbrot.cast&lst=samples/pdp8/mandelbrot.lst) ·
[Motorola MC68000](https://tgtakaoka.github.io/retro-bionic/play.html?cast=samples/mc68000/mandelbrot.cast&lst=samples/mc68000/mandelbrot.lst),
and [every other CPU](docs/mandelbrot.md).

And some of the operating systems:

[CP/M on an 8080](https://tgtakaoka.github.io/retro-bionic/play.html?cast=samples/i8080/cpm80.cast) ·
[MS-DOS on an 8086](https://tgtakaoka.github.io/retro-bionic/play.html?cast=samples/i8086/msdos211_80c86_8087.cast) ·
[Minix on an 8086](https://tgtakaoka.github.io/retro-bionic/play.html?cast=samples/i8086/minix2_80c86.cast) ·
[NitrOS-9 on a 6809](https://tgtakaoka.github.io/retro-bionic/play.html?cast=samples/mc6809/nitros9_mc6809.cast) ·
[Unix V6 on a PDP-11](https://tgtakaoka.github.io/retro-bionic/play.html?cast=samples/dcj11/unix_v6.cast) ·
[2.11BSD on a PDP-11](https://tgtakaoka.github.io/retro-bionic/play.html?cast=samples/dcj11/bsd211.cast) ·
[NetBSD on an NS32016](https://tgtakaoka.github.io/retro-bionic/play.html?cast=samples/ns32016/netbsd20_ns32016.cast).

There are more on [asciinema](https://asciinema.org/~tgtakaoka), and news of the project on
[Bluesky](https://bsky.app/profile/tgtakaoka.bsky.social) and [X](https://x.com/tgtakaoka).

<div align="center">
<img src="docs/images/bionic-demo.gif" alt="Debugging a TMS9900" width="665">
<br><em>A real TMS9900: its registers, its program, every bus cycle of a step, and then a
Mandelbrot set.</em>
</div>

## Related projects

- [**libasm**](https://github.com/tgtakaoka/libasm): the assembler and disassembler for all
  these CPUs
- [**libcli**](https://github.com/tgtakaoka/libcli): the debugger's command line
- [**dip**](https://github.com/tgtakaoka/dip): draws the pinout diagrams

## License

[Apache License, Version 2.0](LICENSE.md).
