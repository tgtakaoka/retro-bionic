# DCJ11 samples

What needs the DCJ11's EIS or FP11, or its board's devices; it also runs
[`samples/pdp11`](../pdp11). The console is the DL11 at 177560.

| Program | What it is |
|---|---|
| `mandelbrot` | The [shared samples](../../docs/samples.md#the-programs) |
| `fmandel` | Single precision on the FP11 |
| `dmandel` | Double precision on the FP11 |
| `clock` | Prints a digit a second from the KW11-L line clock's interrupts, then stops |
| `rh70` | Writes the last block of disk hp0, reads it back and restores it; needs an RP06 image on hp0 |
| `unix_v6`, `unix_v7`, `bsd211` | Boot loaders of the systems below |

## Devices

| Device | Address | What it is |
|---|---|---|
| `DL11` | 177560 | The console; `I DL11 177` drops the parity bit that old systems send, and `I DL11 377` keeps it |
| `DL11B` | 176500 | The network line |
| `KW11L` | 177546 | The line clock, 60 interrupts a second |
| `RH70` | 176700 | A Massbus controller with drives hp0 and hp1; an image is a whole RP06 pack |
| `SWR` | 177570 | The console switches; the default, `I SWR 173030`, starts Unix single-user |

`I` lists them on the board; see [Devices](../../docs/debugger.md#devices).

## Running

Type `L dcj11/mandelbrot.hex` to load a program from the SD card, or `U` and paste the file.
Then `R` resets the CPU and `G` runs it. See [Running
one](../../docs/samples.md#running-one).

## Operating systems

### Unix V6

Bell Labs' [sixth edition](https://en.wikipedia.org/wiki/Version_6_Unix) of 1975, from [Ken
Wellsch's tape](https://www.tuhs.org/Archive/Distributions/Research/Ken_Wellsch_v6/). The
build installs it from the tape in a [PDP-11 simulator](https://github.com/open-simh/simh).

```sh
make unix_v6-dsk
make -C .. sync-sd CARD=/run/media/$USER/<label> DISKS=1
```

The first command downloads the system and makes the disks, and the second copies them to
the [SD card](../../docs/samples.md#putting-them-on-an-sd-card). Then, on the board:

```
L dcj11/unix_v6.hex
R
I DL11 177
G
```

Press Enter, and type `unix` at `@`. It comes up at `#`; `stty -lcase` makes the console
lower-case. In `/usr/mandel`, `as fmandel.s` or `cc -f dmandel.c` makes an `a.out` that
draws the Mandelbrot set.

`I DL11 177` drops the parity bit that Unix sends with each character.

Watch it:
[DCJ11](https://tgtakaoka.github.io/retro-bionic/play.html?cast=samples/dcj11/unix_v6.cast).

### Unix V7

The [seventh edition](https://en.wikipedia.org/wiki/Version_7_Unix) of 1979, from [Keith
Bostic's tape](https://www.tuhs.org/Archive/Distributions/Research/Keith_Bostic_v7/).

```sh
make unix_v7-dsk
make -C .. sync-sd CARD=/run/media/$USER/<label> DISKS=1
```

The first command downloads the system and makes the disks, and the second copies them to
the [SD card](../../docs/samples.md#putting-them-on-an-sd-card). Then, on the board:

```
L dcj11/unix_v7.hex
R
I DL11 177
G
```

Type `boot`, and `hp(0,0)unix` at `: `. It comes up at `#`. `^D` goes on to `login:`, where
`root` has no password. In `/usr/mandel`, `f77 dmandel.f` makes an `a.out` that draws the
Mandelbrot set.

Watch it:
[DCJ11](https://tgtakaoka.github.io/retro-bionic/play.html?cast=samples/dcj11/unix_v7.cast).

### 2.11BSD

Berkeley's [Unix for the
PDP-11](https://www.tuhs.org/Archive/Distributions/UCB/2BSD/2.11BSD/), with TCP/IP, and a
kernel configured for the board.

```sh
make bsd211-dsk
make -C .. sync-sd CARD=/run/media/$USER/<label> DISKS=1
```

The first command downloads the system and makes the disks, and the second copies them to
the [SD card](../../docs/samples.md#putting-them-on-an-sd-card). Then, on the board:

```
L dcj11/bsd211.hex
R
I DL11 177
G
```

Press Enter at `: `. It comes up at `#`. `^D` goes on to `login:`, where `root` has no
password. In `/usr/root`, `cc -O -o dmandel dmandel.c` and `./dmandel` draw the Mandelbrot
set. `halt` stops the system. It can use the [network](../../docs/networking.md).

Watch it:
[DCJ11](https://tgtakaoka.github.io/retro-bionic/play.html?cast=samples/dcj11/bsd211.cast),
[on the
network](https://tgtakaoka.github.io/retro-bionic/play.html?cast=samples/dcj11/bsd211_net.cast),
[building
it](https://tgtakaoka.github.io/retro-bionic/play.html?cast=samples/dcj11/bsd211_build.cast).

`v6/` and `v7/` hold the sources that go on the disks.
