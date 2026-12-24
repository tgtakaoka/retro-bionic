# MC68000 samples

For the MC68000, MC68HC000, MC68HC001, MC68008 and MC68010. The console is the MC6850 at
$FFFFF0, or where the MC68008's shorter address puts that.

| Program | What it is |
|---|---|
| `mandelbrot`, `arith`, `echo`, `echoir`, `echoitr` | The [shared samples](../../docs/samples.md#the-programs) |
| `tas` | Sets a flag with TAS twice, and prints what it read each time |
| `tick` | Echoes each character at the next tick of the tick timer |
| `fmandel_mc68343` | `fmandel` on Motorola's MC68343; not in the repository |
| `cpm68k`, `cpm68kbios` | CP/M-68K's cold boot and BIOS |
| `minix15` | Minix 1.5's boot loader |

## Devices

| Device | Address | What it is |
|---|---|---|
| `ACIA` | $FFFFF0 | MC6850, the console |
| `TICK` | $FFFFE8 | A clock interrupt, 60 times a second, or as the program sets it |
| `DISK` | $FFFFE0 | Drives A to D: 8" floppies, and hard disks of 8 or 32 MB |

`I` lists them on the board; see [Devices](../../docs/debugger.md#devices).

## Running

Type `L mc68000/mandelbrot.s19` to load a program from the SD card, or `U` and paste the
file. Then `R` resets the CPU and `G` runs it. See [Running
one](../../docs/samples.md#running-one).

## Floating point

`fmandel_mc68343` runs on Motorola's [MC68343](https://github.com/bayerf42/MotoFFP) Fast
Floating-Point Firmware of 1983, at $3000. `make fmandel_mc68343` downloads and converts it;
then load `mc68000/mc68343.s19` after the program.

## Operating systems

### CP/M-68K 1.3

[CP/M-68K](https://en.wikipedia.org/wiki/CP/M-68K) is Digital Research's CP/M for the 68000,
from [The Unofficial CP/M Web Site](http://www.cpm.z80.de/), on [a BIOS](cpm68kbios.asm)
written for the board. It runs on the MC68000, MC68008 and MC68010.

```sh
make cpm68k-dsk
make -C .. sync-sd CARD=/run/media/$USER/<label> DISKS=1
```

The first command downloads the system and makes the disks, and the second copies them to
the [SD card](../../docs/samples.md#putting-them-on-an-sd-card). Then, on the board:

```
L mc68000/cpm68k.s19
R
G
```

The first time, `AS68 -I AS68INIT` at `A>` sets up the assembler. B: is yours, with programs
that draw the Mandelbrot set:

| With | Type |
|---|---|
| CBASIC | `B>CBASIC FMANDEL` |
| C, in Motorola's floating point | `B>CCFFP FMANDEL` |
| C, in IEEE floating point | `B>CCIEEE FMANDEL` |
| C, in integers | `B>CC IMANDEL` |

Watch it:
[MC68000](https://tgtakaoka.github.io/retro-bionic/play.html?cast=samples/mc68000/cpm68k_mc68000p.cast),
[MC68010](https://tgtakaoka.github.io/retro-bionic/play.html?cast=samples/mc68000/cpm68k_mc68010p.cast).

### Minix 1.5

[Minix](https://en.wikipedia.org/wiki/Minix) for the Atari ST, rebuilt with [drivers for the
board](minix15). It runs on the MC68000 and MC68010. The build compiles it inside an
emulated Atari ST, in about ten minutes.

```sh
make minix15-dsk
make -C .. sync-sd CARD=/run/media/$USER/<label> DISKS=1
```

The first command downloads the system and makes the disks, and the second copies them to
the [SD card](../../docs/samples.md#putting-them-on-an-sd-card). Then, on the board:

```
L mc68000/minix15.s19
R
G
```

Log in as `root`, without a password. `/etc/mount /dev/hd1 /user` mounts your disk, where
`cc -o imandel imandel.c` and `./imandel` draw the Mandelbrot set. Type `sync` before you
stop the board.

Watch it:
[MC68000](https://tgtakaoka.github.io/retro-bionic/play.html?cast=samples/mc68000/minix15_mc68000p.cast),
[MC68010](https://tgtakaoka.github.io/retro-bionic/play.html?cast=samples/mc68000/minix15_mc68010p.cast),
[building
it](https://tgtakaoka.github.io/retro-bionic/play.html?cast=samples/mc68000/minix15_build_mc68000p.cast).
