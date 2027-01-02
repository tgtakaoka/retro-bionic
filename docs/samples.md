# Samples

[`samples/`](../samples) holds the same small programs written for every supported CPU, in its
own assembly language. Each has its source, a listing, and a ready-made `.s19` or `.hex`
image, so you can run one without building anything.

This page covers what the directories share. Each directory's README says which chips it is
for and what else is in it.

<table>
<thead>
<tr><th>Family</th><th>Directory</th><th>CPUs</th></tr>
</thead>
<tbody>
<tr><td rowspan="3">Motorola 6800</td><td><a href="../samples/mc6800/README.md"><code>mc6800</code></a></td><td>MC6800, MB8861, MC6802, MB8870</td></tr>
<tr><td><a href="../samples/mc6801/README.md"><code>mc6801</code></a></td><td>MC6801, HD6301</td></tr>
<tr><td><a href="../samples/mc68hc11/README.md"><code>mc68hc11</code></a></td><td>MC68HC11A, MC68HC11D</td></tr>
<tr><td rowspan="3">Motorola 6805</td><td><a href="../samples/mc6805/README.md"><code>mc6805</code></a></td><td>MC146805E2</td></tr>
<tr><td><a href="../samples/mc68hc05/README.md"><code>mc68hc05</code></a></td><td>MC68HC05C0</td></tr>
<tr><td><a href="../samples/mc68hc08/README.md"><code>mc68hc08</code></a></td><td>MC68HC08AZ0</td></tr>
<tr><td rowspan="2">Motorola 6809</td><td><a href="../samples/mc6809/README.md"><code>mc6809</code></a></td><td>MC6809, MC6809E</td></tr>
<tr><td><a href="../samples/hd6309/README.md"><code>hd6309</code></a></td><td>HD6309, HD6309E</td></tr>
<tr><td rowspan="2">Motorola 68HC12</td><td><a href="../samples/mc68hc12/README.md"><code>mc68hc12</code></a></td><td>MC68HC12B, MC9S12D, MC9S12X</td></tr>
<tr><td><a href="../samples/mc9s12x/README.md"><code>mc9s12x</code></a></td><td>MC9S12X, with its own instructions</td></tr>
<tr><td>Motorola 68HC16</td><td><a href="../samples/mc68hc16/README.md"><code>mc68hc16</code></a></td><td>MC68HC16Z1</td></tr>
<tr><td>Motorola 68000</td><td><a href="../samples/mc68000/README.md"><code>mc68000</code></a></td><td>MC68000, MC68HC000, MC68HC001, MC68008, MC68010</td></tr>
<tr><td rowspan="3">MOS Technology 6502</td><td><a href="../samples/mos6502/README.md"><code>mos6502</code></a></td><td>MOS6502</td></tr>
<tr><td><a href="../samples/g65sc02/README.md"><code>g65sc02</code></a></td><td>G65SC02, R65C02, W65C02S</td></tr>
<tr><td><a href="../samples/w65c816/README.md"><code>w65c816</code></a></td><td>W65C816S</td></tr>
<tr><td rowspan="6">Zilog Z80</td><td><a href="../samples/z80/README.md"><code>z80</code></a></td><td>Z80, NSC800</td></tr>
<tr><td><a href="../samples/kl5c8400/README.md"><code>kl5c8400</code></a></td><td>KL5C8400</td></tr>
<tr><td><a href="../samples/kl5c80/README.md"><code>kl5c80</code></a></td><td>KL5C80A12</td></tr>
<tr><td><a href="../samples/z180/README.md"><code>z180</code></a></td><td>Z180, HD64180S</td></tr>
<tr><td><a href="../samples/z280/README.md"><code>z280</code></a></td><td>Z280</td></tr>
<tr><td><a href="../samples/z380/README.md"><code>z380</code></a></td><td>Z380</td></tr>
<tr><td rowspan="2">Zilog Z8000</td><td><a href="../samples/z8002/README.md"><code>z8002</code></a></td><td>Z8002</td></tr>
<tr><td><a href="../samples/z8001/README.md"><code>z8001</code></a></td><td>Z8001</td></tr>
<tr><td rowspan="3">Zilog Z8</td><td><a href="../samples/z86/README.md"><code>z86</code></a></td><td>Z86C91</td></tr>
<tr><td><a href="../samples/z88/README.md"><code>z88</code></a></td><td>Z88C00 (Super8)</td></tr>
<tr><td><a href="../samples/z8/README.md"><code>z8</code></a></td><td>Code that the two share</td></tr>
<tr><td rowspan="2">Intel MCS-48, MCS-51</td><td><a href="../samples/i8048/README.md"><code>i8048</code></a></td><td>P8048, P8039, MSM80C39</td></tr>
<tr><td><a href="../samples/i8051/README.md"><code>i8051</code></a></td><td>P8051, P80C51, P80C52</td></tr>
<tr><td rowspan="2">Intel 8080, 8085</td><td><a href="../samples/i8080/README.md"><code>i8080</code></a></td><td>P8080</td></tr>
<tr><td><a href="../samples/i8085/README.md"><code>i8085</code></a></td><td>P8085</td></tr>
<tr><td rowspan="4">Intel 8086</td><td><a href="../samples/i8086/README.md"><code>i8086</code></a></td><td>80C86, 80C88, V20, V30</td></tr>
<tr><td><a href="../samples/i8087/README.md"><code>i8087</code></a></td><td>80C86, 80C88 with an 8087</td></tr>
<tr><td><a href="../samples/i80186/README.md"><code>i80186</code></a></td><td>80C186XL</td></tr>
<tr><td><a href="../samples/v30/README.md"><code>v30</code></a></td><td>V20, V30 running 8080 code</td></tr>
<tr><td rowspan="2">Intel MCS-96</td><td><a href="../samples/i8096/README.md"><code>i8096</code></a></td><td>P8095BH, N8097BH, S80C196KB, S80C196KC</td></tr>
<tr><td><a href="../samples/i80296/README.md"><code>i80296</code></a></td><td>S80296SA</td></tr>
<tr><td rowspan="4">TI TMS9900</td><td><a href="../samples/tms9900/README.md"><code>tms9900</code></a></td><td>TMS9900, TMS9980, TMS9981</td></tr>
<tr><td><a href="../samples/tms9995/README.md"><code>tms9995</code></a></td><td>TMS9995</td></tr>
<tr><td><a href="../samples/tms99105/README.md"><code>tms99105</code></a></td><td>TMS99105, TMS99110</td></tr>
<tr><td><a href="../samples/tms99110/README.md"><code>tms99110</code></a></td><td>TMS99110, with its floating point</td></tr>
<tr><td rowspan="2">TI microcontrollers</td><td><a href="../samples/tms7000/README.md"><code>tms7000</code></a></td><td>TMS7000, TMS7001, TMS7002, TMS70C00, TMS70C02</td></tr>
<tr><td><a href="../samples/tms370/README.md"><code>tms370</code></a></td><td>TMS370C250</td></tr>
<tr><td>TI TMS320</td><td><a href="../samples/tms320c1x/README.md"><code>tms320c1x</code></a></td><td>TMS320C15</td></tr>
<tr><td>DEC PDP-8</td><td><a href="../samples/pdp8/README.md"><code>pdp8</code></a></td><td>IM6100, HD6120</td></tr>
<tr><td rowspan="2">DEC PDP-11</td><td><a href="../samples/pdp11/README.md"><code>pdp11</code></a></td><td>DCT11, DCJ11</td></tr>
<tr><td><a href="../samples/dcj11/README.md"><code>dcj11</code></a></td><td>DCJ11, with its floating point</td></tr>
<tr><td rowspan="2">National SC/MP</td><td><a href="../samples/ins8060/README.md"><code>ins8060</code></a></td><td>INS8060 (SC/MP II)</td></tr>
<tr><td><a href="../samples/ins8070/README.md"><code>ins8070</code></a></td><td>INS8070 (SC/MP III)</td></tr>
<tr><td rowspan="2">National NS32000</td><td><a href="../samples/ns32016/README.md"><code>ns32016</code></a></td><td>NS32016</td></tr>
<tr><td><a href="../samples/ns32081/README.md"><code>ns32081</code></a></td><td>NS32016 with an NS32081</td></tr>
<tr><td rowspan="3">Hitachi</td><td><a href="../samples/h16/README.md"><code>h16</code></a></td><td>HD641016 (H16)</td></tr>
<tr><td><a href="../samples/h8300/README.md"><code>h8300</code></a></td><td>H8/323</td></tr>
<tr><td><a href="../samples/h8500/README.md"><code>h8500</code></a></td><td>H8/510, H8/536</td></tr>
<tr><td rowspan="2">RCA COSMAC</td><td><a href="../samples/cdp1802/README.md"><code>cdp1802</code></a></td><td>CDP1802</td></tr>
<tr><td><a href="../samples/cdp1804a/README.md"><code>cdp1804a</code></a></td><td>CDP1804A</td></tr>
<tr><td rowspan="2">Panafacom MN1610</td><td><a href="../samples/mn1610/README.md"><code>mn1610</code></a></td><td>MN1613, MN1613A</td></tr>
<tr><td><a href="../samples/mn1613/README.md"><code>mn1613</code></a></td><td>MN1613, MN1613A, with their own instructions</td></tr>
<tr><td>Fairchild F8</td><td><a href="../samples/f3850/README.md"><code>f3850</code></a></td><td>F3850</td></tr>
<tr><td>General Instrument CP1600</td><td><a href="../samples/cp1600/README.md"><code>cp1600</code></a></td><td>CP1610</td></tr>
<tr><td>Signetics 2650</td><td><a href="../samples/scn2650/README.md"><code>scn2650</code></a></td><td>SCN2650</td></tr>
<tr><td>Toshiba TLCS-90</td><td><a href="../samples/tlcs90/README.md"><code>tlcs90</code></a></td><td>TMP90C802, TMP90P802</td></tr>
</tbody>
</table>

Two more directories hold no CPU's programs: [`arith`](../samples/arith/README.md) is the
[reference](#the-reference-implementation) that runs on your PC, and
[`networking`](../samples/networking/README.md) is a demo of two boards on one network.

## The programs

| Program | What it does |
|---|---|
| `mandelbrot` | Draws the Mandelbrot set as ASCII art, in 16-bit integers. [Watch every chip do it](mandelbrot.md) |
| `fmandel`, `dmandel` | The same picture in [floating point](#floating-point), single and double precision |
| `arith` | Checks add, subtract, multiply, divide and compare, and prints the results |
| `arith_ffp` | Checks every routine of our [fast floating point](#fast-floating-point), and prints the results in hex |
| `echo` | Prints back what you type, polling the serial port |
| `echoir` | The same, receiving by interrupt |
| `echoitr` | Receives and transmits by interrupt, and prints each character's code in hex and binary |

`arith` and `arith_ffp` end by themselves. The others run until you stop them or type Ctrl-@
(NUL).

Related chips share code. A chip runs its family's older programs unchanged, and has a
directory of its own only for what its own instructions or devices improve.

## Floating point

Plain `fmandel` and `dmandel` run on floating-point hardware: an 8087, NS32081 or FP11, or
the MN1613's and TMS99110's own instructions. A chip without any runs `fmandel_<library>`
instead, where the library does the arithmetic in software. The library is an image of its
own, loaded after the program as if it were a ROM on the board:

```
L mc6809/fmandel_ffp.s19
L mc6809/ffp.s19
```

| Library | What it is | Used by |
|---|---|---|
| `ffp` | Our own [fast floating point](#fast-floating-point) | 29 directories |
| `mc6839` | Motorola's [MC6839](https://github.com/brouhaha/fp09) floating-point ROM | [`mc6809`](../samples/mc6809/README.md) |
| `hc11fp` | Motorola's HC11FP, from [application note AN974](https://www.bitsavers.org/components/motorola/_appNotes/AN-0974_MC68HC11_Floating-Point_Package.pdf) | [`mc68hc11`](../samples/mc68hc11/README.md) |
| `mc68343` * | Motorola's [MC68343](https://github.com/bayerf42/MotoFFP) Fast Floating-Point Firmware | [`mc68000`](../samples/mc68000/README.md) |
| `fpal` * | Intel's [8080/8085 Floating-Point Arithmetic Library](https://github.com/ogdenpm/intel80tools) | [`i8080`](../samples/i8080/README.md) |
| `fpal96` * | Intel's [8096 Floating-Point Arithmetic Library](https://mark-ogden.uk/files/intel/msdos/asm96/1.4/) | [`i8096`](../samples/i8096/README.md) |
| `e8087` * | Intel's [8087 emulator](https://mark-ogden.uk/files/intel/Intel86/libraries.86/) | [`i8086`](../samples/i8086/README.md) |
| `fplib51` * | GmEsoft's [FPLIB-51](https://github.com/GmEsoft/FPLIB-51) | [`i8051`](../samples/i8051/README.md) |
| `z8fp` | Zilog's Z8 library, from its [technical notes](../samples/z8/README.md) TN0001-TN0004 | [`z86`](../samples/z86/README.md), [`z88`](../samples/z88/README.md) |
| `z8070` * | Zilog's Z8070 emulator, from [CP/M-8000](http://www.cpm.z80.de/download/cpm8k11.zip) | [`z8002`](../samples/z8002/README.md), [`z8001`](../samples/z8001/README.md) |
| `wozfp` | Rankin and Wozniak's [6502 routines](https://6502.org/source/floats/wozfp1.txt) of 1976 | [`mos6502`](../samples/mos6502/README.md) |
| `mpm207fp` | Our own routines in the format of RCA's CDP18S827, from its [manual](https://archive.org/details/mpm207full) | [`cdp1802`](../samples/cdp1802/README.md), [`cdp1804a`](../samples/cdp1804a/README.md) |

\* Not in the repository, for its license or copyright. `make` in that directory downloads and
converts it; the README there names the target.

### Fast floating point

`ffp` is a small single-precision library written for this project, in the spirit of
Motorola's MC68343. It trades exactness at the edges for speed:

- Numbers have the IEEE single layout, and results are truncated, not rounded.
- There are no infinities, NaNs, denormals or flags. An overflow gives the largest number,
  and an underflow gives zero.
- It adds, subtracts, multiplies, divides, compares, and converts to and from integers and
  long integers. Programs call it through a jump table at its load address.

Every version follows the same rules, so all draw the same picture. The comment at the top
of each source file describes the registers it uses, and
[`ffp.hpp`](../samples/arith/ffp.hpp) is the same library in C++.

`arith_ffp` checks a library. It calls every routine on fixed numbers and prints the
bits of each in hex, `3F800000` for 1.0, to show truncation in the lowest bit:

```
3F800000 / 40400000 = 3EAAAAAA
BFC00000 < 3FC00000
int C0200000 = FFFE
```

The second line compares two floats, and `int` and `long` convert one to a 16-bit and a
32-bit integer. [`arith_ffp.golden`](../samples/arith/arith_ffp.golden) has the right answers.

## Running one

1. Plug in the CPU's board and [connect](build.md#serial-ports) to the console at 115200.
2. Load a program. Either press `U` and paste the contents of the `.s19` or `.hex` file, or
   put it on the [SD card](#putting-them-on-an-sd-card) and type `L mc6809/mandelbrot.s19`.
3. Press `R` to reset the CPU, then `G` to run. `S` single-steps instead, and `r` shows the
   registers. Reset after every load: the CPU reads its start address then.
4. To stop, send any character to the [second USB serial port](build.md#serial-ports), or
   flip the base's HALT/RUN switch.

The programs use a serial chip that the debugger emulates, an MC6850 or an i8251, and its
other end is your console. What you type goes to the running program, and what it prints
comes back. Some directories also have versions for the CPU's own serial port, which need a
[firmware option](debugger.md#on-chip-serial-ports).

## Putting them on an SD card

The Teensy's SD card has one folder per sample directory. With the card mounted on your PC,

```sh
cd samples
make sync-sd CARD=/run/media/$USER/BENCH2
```

copies every directory's images into its folder on the card, writing only those that differ.
`DELETE=1` also deletes everything else in those folders, sources, casts, `bench/` and the
images `samples/` no longer has. It keeps the disks, the boot images and the card's other
folders. `CARD` has to be the mount point of a vfat card under `/run/media` or `/media`;
anything else is refused.

`DISKS=1` also copies the operating systems' `.dsk` images that are built, including the
ones a directory shares with another (`v30/cpm80a.dsk` is `i8080/cpm80a.dsk`). It copies
only the disks the card doesn't have, so a user disk with saved files is never overwritten;
`DISKS=new` also replaces the disks that differ, user disks included.

[Operating systems](operating-systems.md) lists the systems, with links to how each is made.

## Building a sample

You need this only to change one. The assembler is `asm`, from
[libasm](https://github.com/tgtakaoka/libasm). With it on your `PATH`:

```sh
cd samples/mc6809
make
```

builds every program there, with a listing (`.lst`) of each.

## The reference implementation

[`samples/arith/`](../samples/arith/README.md) has the same programs in C, C++ and BASIC. They
run on your PC, and show what a port on a real chip should print.

## Why Mandelbrot

It is small, it needs nothing but arithmetic, and you can see at once that a CPU is working:
the picture appears on your terminal, character by character.
