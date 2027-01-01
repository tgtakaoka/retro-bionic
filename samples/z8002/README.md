# Z8002 samples

For the Z8002. The console is the i8251 at 0140H.

| Program | What it is |
|---|---|
| `mandelbrot`, `arith`, `echo`, `echoir`, `echoitr` | The [shared samples](../../docs/samples.md#the-programs) |
| `fmandel_ffp` | `fmandel` on `ffp` |
| `arith_ffp` | Checks every routine of `ffp`, which it includes |
| `fmandel_z8070` | `fmandel` on Zilog's Z8070 emulator; not in the repository |
| `fpefix` | A fix that the build patches into that emulator |
| `cpm8002`, `cpm8000bios`, `cpm8000glue`, `pcpm8002`, `pcpm8000bios` | CP/M-8000 1.1's and 1.2's cold boots, BIOSes and glue |

## Devices

| Device | Address | What it is |
|---|---|---|
| `USART` | 0140H | i8251, the console |
| `DISK` | 0150H | Drives A to D. An image is an 8" floppy of 256256 bytes or a hard disk of 8 MB |

`I` lists them on the board; see [Devices](../../docs/debugger.md#devices).

## Running

Type `L z8002/mandelbrot.hex` to load a program from the SD card, or `U` and paste the file.
Then `R` resets the CPU and `G` runs it. See [Running
one](../../docs/samples.md#running-one).

## Floating point

`fmandel_ffp` runs on our [fast floating point](../../docs/samples.md#fast-floating-point),
[`ffp.inc`](ffp.inc), at 5000H. After the program, load `z8002/ffp.hex`.

`fmandel_z8070` runs the Z8070 FPU's instructions on Zilog's emulator from CP/M-8000, loaded
apart. `make fmandel_z8070` downloads it and links it with its trap handler; then load
`z8002/z8070_fpe.hex` after the program.

## Operating systems

### CP/M-8000 1.1

[CP/M-8000](https://en.wikipedia.org/wiki/CP/M-8000) is Digital Research's CP/M for the
Z8000, from [The Unofficial CP/M Web Site](http://www.cpm.z80.de/), on [a
BIOS](cpm8000bios.inc) written for the board.

```sh
make cpm8000-dsk
make -C .. sync-sd CARD=/run/media/$USER/<label> DISKS=1
```

The first command downloads the system and makes the disks, and the second copies them to
the [SD card](../../docs/samples.md#putting-them-on-an-sd-card). Then, on the board:

```
L z8002/cpm8002.hex
R
G
```

It has a C compiler. To draw the Mandelbrot set:

```
A>ZCC -C -M1 B:IMANDEL.C
A>LD8K -W -I -O B:IMANDEL.Z8K STARTUP.O B:IMANDEL.O -LCPM
A>B:IMANDEL
```

`FMANDEL.C` is built the same way, and uses Zilog's floating-point emulator, which is part
of the system. To boot again later, load the boot image again first.

Watch it:
[Z8002](https://tgtakaoka.github.io/retro-bionic/play.html?cast=samples/z8002/cpm8000.cast).

### CP/M-8000 1.2

The next version survives as [source code](http://www.cpm.z80.de/download/8k0583.zip) from
1983. `make pcpm8000-dsk` compiles it on the board, under 1.1, so keep the board connected
and 1.1's disks on the card. Then load `z8002/pcpm8002.hex`.

Watch it:
[Z8002](https://tgtakaoka.github.io/retro-bionic/play.html?cast=samples/z8002/pcpm8000.cast).

`cpm8000/` holds the files that go on the disks.
