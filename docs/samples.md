# Samples

[`samples/`](../samples) holds the same handful of programs ported to every supported
architecture — 57 CPU directories plus one host-side reference. Each contains the assembly
source, a listing, and a pre-built `.s19` or `.hex` ready to paste into the debugger.

## The programs

| Program | What it does |
|---|---|
| `mandelbrot` | Draws the Mandelbrot set as ASCII art. The cross-architecture benchmark; see [its timings](mandelbrot.md). |
| `fmandel` | Floating-point variant, for targets with FP instructions (MN1613, TMS99110, 8087, NS32081, Z8070 emulated on the Z8002 and Z8001), the MC6839 floating-point ROM (MC6809), the HC11FP package (MC68HC11), the MC68343 Fast Floating-Point Firmware (MC68000), Zilog's Z8 floating point library (Z86C91 and Z88C00), the Rankin/Wozniak floating point routines (MOS6502 and G65SC02), Intel's 8087 emulator E8087 (8086 with no 8087), Intel's FPAL (8080 and 8085), Intel's FPAL96 (8096, 80C196 and 80296SA), GmEsoft's FPLIB-51 (8051), our own routines in the format of RCA's MPM-207 (CDP1802, and built with CDP1804A instructions for the CDP1806A), or our own fast floating point in the spirit of MC68343 FFP (8086, Z8002, Z8001, MC6809, and rewritten for the HD6309, and MC6801, which the HD6301 and MC68HC11 also run, tuned for the MC68HC11, and MC6800; MC146805E2, with MUL for the MC68HC05C0, and rewritten for the MC68HC08AZ0; H16; H8/500; DCT11; Z80 and KL5C80, with MLT for the Z180 and MULTUW for the Z280 and Z380; MC68HC12 and MC68HC16; MN1610 code on the MN1613; TMS9900, and tuned for the TMS9995 and TMS99105; INS8070; NS32016) |
| `dmandel` | Double-precision `fmandel` (DCJ11 FP11, 8087) |
| `arith` | Arithmetic test suite — add, subtract, multiply, divide, negate, shift, and the resulting flags |
| `echo` | Serial echo, polled |
| `echoir` | Serial echo with an interrupt-driven receiver |
| `echoitr` | Serial echo with an interrupt-driven receiver *and* transmitter |

Shared assembly includes sit alongside them — `queue.inc`, `mc6850.inc`, `i8251.inc`,
`usart.inc`, plus per-CPU register definitions.

Where a family runs the same binary code, each CPU directory's `.asm` is only a harness:
the `cpu` directive, the reset entry and vectors, and setup. The program itself is a
shared include in the family's base directory, so a new variant adds harnesses, not
copies. `samples/i8086` holds the x86 programs (`mandelbrot.inc`, `arith.inc`, `echo*.inc`,
the `io.inc` console), which the `samples/i8087`, `samples/i80186` and `samples/v30` harnesses
include (the 80186 has its own `mandelbrot.inc`), and `samples/ns32016` the ones
`samples/ns32081` does; a
shared include names no CPU and stays in the 8086 instruction set.

A few directories carry real vintage software as well:
[`samples/mc6809/ASSIST09.S19`](../samples/mc6809/ASSIST09.S19),
[`samples/mc6809/BASIC9.S19`](../samples/mc6809/BASIC9.S19) and
[`samples/mc6809/mc6839.inc`](../samples/mc6809/mc6839.inc), Motorola's MC6839
floating-point ROM converted from its public-domain sources, which `fmandel_mc6839` calls;
`make` splits the `fmandel_mc6839`
image in two: `fmandel_mc6839.s19`, the program, and `mc6839.s19`, the ROM at 4000,
to load like the chip it came in, after the program;
[`samples/mc68hc11/hc11fp.inc`](../samples/mc68hc11/hc11fp.inc) is HC11FP, the
floating-point package of Motorola's application note AN974, converted from its
freely distributed source for the MC68HC11 `fmandel_hc11fp`;
[`samples/z8/z8fp.inc`](../samples/z8/z8fp.inc) is the Z8 floating point library of
Zilog's technical notes TN0001-TN0004, converted from their source archives with three
fixes to its addition; `z8fp.asm` in [`samples/z86`](../samples/z86) and
[`samples/z88`](../samples/z88) assembles it alone at 3000 behind a jump table, the
firmware the Z86C91 and Z88C00 `fmandel_z8fp` casts load from the SD card;
[`samples/mos6502/wozfp.inc`](../samples/mos6502/wozfp.inc) is Roy Rankin and Steve Wozniak's
floating point routines from Dr. Dobb's Journal, August 1976, converted from the text on
6502.org with Rankin's erratum to LOG; `wozfp.asm` assembles them alone at their listing's
addresses behind a jump table at 1C00, the firmware the MOS6502 and G65SC02 `fmandel_wozfp` casts
load from the SD card. The 68000's `fmandel_mc68343` calls Motorola's
MC68343 Fast Floating-Point Firmware, which is not in the repository: `make fmandel_mc68343`
downloads
its 1983 sources with [`mc68343-fetch.py`](../debugger/mc68000/tools/mc68343-fetch.py),
converts them with [`mc68343-conv.py`](../debugger/mc68000/tools/mc68343-conv.py) into
`samples/mc68000/mc68343.inc`, and makes `mc68343.s19`, the firmware to load like the ROMs it
came in, beside `fmandel_mc68343.s19`. The Z8002 and Z8001 `fmandel_z8070`s trap into Zilog's
Z8070 emulator, `FPE.O` of CP/M-8000, which is not in the repository either: `make
fmandel_z8070` links it with its trap shim into `z8070_fpe.hex`, loaded the same way beside
`fmandel_z8070.hex`.
`samples/i8086/fmandel_e8087` runs the 8087 `fmandel` on an 8086 with no 8087, on Intel's
8087 emulator E8087, which is not in the repository either: `make e8087` downloads it with
[`e8087-fetch.py`](../debugger/i8086/tools/e8087-fetch.py), locates it at 4000H as
`e8087.hex` with [`omf-link.py`](../scripts/omf-link.py), and makes each FWAIT and escape
of the program an INT to it with [`e8087-fixup.py`](../scripts/e8087-fixup.py).
The 8080's `fmandel_fpal` calls Intel's 8080/8085 Floating-Point Arithmetic Library, which is not
in the repository: `make fmandel_fpal` downloads FPAL.LIB and converts it with
[`fpal-conv.py`](../debugger/i8080/tools/fpal-conv.py) into `samples/i8080/fpal.inc`, and
makes `fpal.hex`, the library at 4000H, which goes on the SD card for `L` to load like a
ROM, beside `fmandel_fpal.hex`. The 8096's `fmandel_fpal96` calls Intel's
8096 Floating-Point Arithmetic Library FPAL96, which is not in the repository either: `make
fmandel_fpal96` downloads it and links it at 4000H as `fpal96.hex` with
[`fpal96-link.py`](../debugger/i8096/tools/fpal96-link.py). The 8051's `fmandel_fplib51` runs P-code on
GmEsoft's FPLIB-51, GPL-3.0 and not in the repository: `make fmandel_fplib51` downloads it and converts
it to `fplib51.hex` at 4000H with [`fplib51-convert.py`](../debugger/i8051/tools/fplib51-convert.py),
which also fixes X+0 and X-0 taking the sign of the zero.
The CDP1802's `fmandel_mpm207fp` calls [`mpm207fp.inc`](../samples/cdp1802/mpm207fp.inc), our own FADD,
FSUB and FMPY in the 32-bit format and register convention of RCA's CDP18S827 package
(manual MPM-207), whose code shipped only on a diskette that isn't online; `mpm207fp.asm`
assembles them alone behind a jump table at 4000H, the firmware the CDP1802 `fmandel_mpm207fp` cast
loads from the SD card. `samples/cdp1804a` builds them, and its `fmandel_mpm207fp`, with CDP1804A
instructions (SCAL/SRET, RLDI, RLXA/RSXD, DBNZ) as `mpm207fp_1804a.hex`.
The 8086's `fmandel_ffp` calls [`ffp.asm`](../samples/i8086/ffp.asm), our own fast single
precision in the IEEE layout, truncating, with no NaN, infinity or denormals, behind a jump
table at 3000H, the firmware its cast loads from the SD card; `samples/i80186` runs the same
program and library on the 80C186XL.
The Z8002 and Z8001's `fmandel_ffp` call [`ffp.inc`](../samples/z8002/ffp.inc), our own fast single
precision floating point in the spirit of Motorola's MC68343 FFP: IEEE single layout, truncated
results, no infinities or NaNs, and products from three 16-bit MULTs, two for a square.
`ffp.asm` assembles it alone behind a jump table at 5000H, the firmware the cast loads from
the SD card as `z8002/ffp.hex`; the Z8001's runs segmented from `<<0>>5000H` as `z8001/ffp.hex`.
The MC6809's `fmandel_ffp` calls [`ffp.inc`](../samples/mc6809/ffp.inc), the same fast single
precision in MC6809 code, products from 8x8 MULs, eight or five for a square;
[`samples/hd6309/ffp.inc`](../samples/hd6309/ffp.inc) rewrites its FADD, FSUB and FMUL with
HD6309 instructions, Q-register shifts and a MULD among them. Each `ffp.asm` assembles the
library alone behind a jump table at 4000, the firmware the cast loads from the SD card as
`mc6809/ffp.s19` or `hd6309/ffp.s19`.
The MC6801's `fmandel_ffp` calls [`ffp.inc`](../samples/mc6801/ffp.inc), the same in MC6801
code, its accumulator and working storage in the direct page, which the HD6301 and
MC68HC11 casts run unchanged; `ffp.asm` assembles it alone behind a jump table at 4000,
loaded from the SD card as `mc6801/ffp.s19`.
The MC68HC11's [`ffp.inc`](../samples/mc68hc11/ffp.inc) is that code tuned with MC68HC11
instructions, loaded as `mc68hc11/ffp.s19` in its place.
The MC6800's `fmandel_ffp` calls [`ffp.inc`](../samples/mc6800/ffp.inc), the same in MC6800
code, which has no MUL: its 8x8 products come from a table of quarter squares,
[`qsquare.inc`](../samples/mc6800/qsquare.inc), loaded with the library as `mc6800/ffp.s19`.
The MC6805 family's `fmandel_ffp` calls [`ffp.inc`](../samples/mc6805/ffp.inc), the same fast
single precision in MC6805 code with its operands in page 0: the A register points to A, X to
B, and the result lands in FPA there. The MC146805E2, which has no MUL, takes its 8x8 products
from quarter-square tables in [`ffp_fmul.inc`](../samples/mc6805/ffp_fmul.inc); the MC68HC05C0
and MC68HC08AZ0 use MUL, [`samples/mc68hc05/ffp_fmul.inc`](../samples/mc68hc05/ffp_fmul.inc),
eight or five for a square, and [`samples/mc68hc08/ffp.inc`](../samples/mc68hc08/ffp.inc)
rewrites the rest with HC08 instructions where they pay. Each `ffp.asm` assembles the library
alone behind a jump table, at 0400 for the MC146805E2 and MC68HC05C0 and at 4000 for the
MC68HC08AZ0, the firmware the cast loads from the SD card as `mc6805/ffp.s19`,
`mc68hc05/ffp.s19` or `mc68hc08/ffp.s19`.
The H16's `fmandel_ffp` calls [`ffp.inc`](../samples/h16/ffp.inc), the same fast single
precision in HD641016 code, products from three 16-bit MULXU.Ws, two for a square. `ffp.asm`
assembles it alone behind a jump table at 4000, the firmware the cast loads from the SD card
as `h16/ffp.s19`.
The H8/500's `fmandel_ffp` calls [`ffp.inc`](../samples/h8500/ffp.inc), the same fast single
precision in H8/500 code, products from three MULXU.Ws, two for a square. `ffp.asm` assembles
it alone and position independent behind a jump table at 4000, the firmware the cast loads
from the SD card as `h8500/ffp.s19`. `fmandel_ffp` copies the library and its loop to F680,
their variables there too: the H8/536's on-chip RAM, off the bus, and plain memory on the
H8/510.
The DCT11's `fmandel_ffp` calls [`ffp.asm`](../samples/pdp11/ffp.asm), the same fast single
precision in base PDP-11 code, products by shift and add with no MUL, assembled alone behind a
jump table at 20000, the firmware the cast loads from the SD card as `pdp11/ffp.hex`.
The Z80's `fmandel_ffp` calls [`ffp.inc`](../samples/z80/ffp.inc), the same fast single
precision in Z80 code, without the alternate registers, products from 16x8 shift-and-add
multiplies, which the KL5C80A12 cast runs unchanged; `samples/z180`, `samples/z280` and
`samples/z380` assemble it with an `ffp_mul.inc` of their own, products from MLTs, eight or five
for a square, or from MULTUWs, three or two, the Z380's FADD and FSUB rewritten with its word
shifts, and run the same [`fmandel_ffp.inc`](../samples/z80/fmandel_ffp.inc) in harnesses of
their own.
Each `ffp.asm` assembles the library behind a jump table at 4000H, the firmware the cast loads
from the SD card as `<arch>/ffp.hex`.
The MC68HC12's `fmandel_ffp` calls [`ffp.inc`](../samples/mc68hc12/ffp.inc), the same fast
single precision in CPU12 code, products from three EMULs, two for a square, behind a jump
table at 6000 loaded as `mc68hc12/ffp.s19`; the MC68HC16's
[`ffp.inc`](../samples/mc68hc16/ffp.inc) keeps A in E:D and loads at 4000 as
`mc68hc16/ffp.s19`.
The MN1610's `fmandel_ffp` calls [`ffp.asm`](../samples/mn1610/ffp.asm), the same fast single
precision in MN1610 code, products from a table of quarter squares, assembled alone behind a
jump table at X'4000', its entry vectors in the zero page, the firmware the cast on the MN1613
loads from the SD card as `mn1610/ffp.hex`.
The TMS9900's `fmandel_ffp` calls [`ffp.inc`](../samples/tms9900/ffp.inc), the same fast
single precision in TMS9900 code, products from three 16-bit MPYs, two for a square, run in
the caller's workspace. `ffp.asm` assembles it alone behind a jump table at `>3000`, below the
TMS9980's 16 KB, the firmware the cast loads from the SD card as `tms9900/ffp.hex`; the same
image runs on the TMS9980, TMS9981, TMS9995 and TMS99105. The TMS9995's own `ffp.hex`, which
its `fmandel_ffp` loads, moves FMUL's bytes through its on-chip workspace instead of the slow
SWPB, and the TMS99105's own [`ffp.inc`](../samples/tms99105/ffp.inc) adds and shifts
mantissas with AM, SM, SLAM and SRAM, both behind the same jump table.
The INS8070's `fmandel_ffp` calls [`ffp.inc`](../samples/ins8070/ffp.inc), the same fast
single precision in INS8070 code, products from four MPYs, two for a square, its operands and
working storage in on-chip RAM. `ffp.asm` assembles it alone behind a jump table at X'4000',
the firmware the cast loads from the SD card as `ins8070/ffp.hex`.
The NS32016's `fmandel_ffp` calls [`ffp.inc`](../samples/ns32016/ffp.inc), the same fast single
precision in NS32016 code, its products whole from one MEID and its quotients from one DEID.
`ffp.asm` assembles it alone behind a jump table at 1000, the firmware the cast loads from the SD
card as `ns32016/ffp.hex`.

A few boards boot an operating system from disk images on the SD card: see
[operating-systems.md](operating-systems.md).

## The reference implementation

[`samples/arith/`](../samples/arith) is the golden model, compiled and run on the host rather
than on a target. It holds C++ implementations of each operation (`add.cpp`, `div.cpp`,
`mul.cpp`, `neg.cpp`, `shift.cpp`, `sub.cpp`, with `flags.hpp`), the original BASIC
listings the Mandelbrot ports derive from (`mandelbrot.bas`, `fmandel.bas`), and a C version
(`mandelbrot.c`), with `imandel.c`, the same in K&R C with 16-bit `int`s, and `fmandel.c`
and `dmandel.c`, `fmandel` in K&R C with `float` and `double`. When a port
misbehaves on real silicon, this is what its output is compared against.

## Building a sample

Each CPU directory has a Makefile driving the `asm` tool from
[libasm](https://github.com/tgtakaoka/libasm):

```make
ASM=asm

all: echo.s19 echoir.s19 echoitr.s19 arith.s19 mandelbrot.s19 \
     fmandel_mc6839.s19 mc6839.s19 fmandel_ffp.s19 ffp.s19 \
     mc6x09.s19 nitros9.s19 mc6829.s19 nitros9l2.s19

%.s19:	%.asm
	$(ASM) -l $*.lst -o $@ $<
```

So with `asm` on your `PATH`:

```sh
cd samples/mc6809
make
```

The committed `.s19`/`.hex` files mean you do not have to build anything to try a target.

## Running one

1. Plug in the CPU board and connect to the console at 115200.
2. Press `U` to start an upload, then paste the contents of the `.s19` or `.hex` file.
3. Press `R` to reset, `r` to see the registers, `S` to step, or `G` to let it run.

The `echo` programs talk to the emulated MC6850 or i8251 — or, on microcontroller targets,
to the on-chip serial port. That traffic shares the debugger console, so whatever you type
goes to the running program and its output comes straight back at you. The second USB serial
port is not involved; it is the software HALT (see [build.md](build.md)), which is how you
stop the program afterwards.

## Putting them on an SD card

`L` loads an image from the board's SD card and `F` lists it, one folder
per sample directory: `L i8080/mandelbrot.hex`. With the card mounted on
the host,

```sh
cd samples
make sync-sd CARD=/run/media/$USER/BENCH2
```

copies every directory's `.hex`, `.s19`, `.s28` and `.s37` images, the
vintage ROMs and the boot images `make <os>-dsk` built included, into its
folder on the card. It writes only the images that differ. `DELETE=1` also
deletes everything else in those folders, sources, casts, `bench/` and the
images `samples/` no longer has, but keeps their `.dsk` disks and the boot
images, which the directory's `.gitignore` names; the card's other folders
and files stay. Listings, casts, scenarios, `bench/` and downloads
stay on the host. `CARD` has to be the mount point of a vfat card under
`/run/media` or `/media`; anything else is refused.

`DISKS=1` also copies the operating systems' `.dsk` images that are built,
including the ones a directory shares with another (`v30/cpm80a.dsk` is
`i8080/cpm80a.dsk`). It copies only the disks the card doesn't have, so a
user disk with saved files is never overwritten; `DISKS=new` also replaces
the disks that differ, user disks included.

`make` in `samples/` lists these targets and every directory's `<os>-dsk`;
[operating-systems.md](operating-systems.md) has what each system needs.

## Why Mandelbrot

Because it is small, it is pure computation, and it exercises multiply and divide hard.
Porting it to every architecture makes the machines directly comparable: targets with
hardware multiply and divide (TMS9995, TMS99105, MC68HC08AZ0, P8095BH, TMS370) finish it
dramatically faster than those without (MCS-48, CDP1802), and the difference is visible as
the picture paints on screen.
