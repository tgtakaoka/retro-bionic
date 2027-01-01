# Z8001 samples

Segmented programs for the Z8001. The console is the i8251 at 0140H.

| Program | What it is |
|---|---|
| `mandelbrot`, `arith`, `echo`, `echoir`, `echoitr` | The [shared samples](../../docs/samples.md#the-programs) |
| `*_nonseg` | The shared samples nonsegmented, in the Z8002's code |
| `fmandel_ffp` | `fmandel` on `ffp` |
| `arith_ffp` | Checks every routine of `ffp`, which it includes |
| `fmandel_z8070` | `fmandel` on Zilog's Z8070 emulator; not in the repository |
| `cpm8001`, `cpm8000bios`, `pcpm8001`, `pcpm8000bios` | CP/M-8000 1.1's and 1.2's cold boots and BIOSes |

## Devices

| Device | Address | What it is |
|---|---|---|
| `USART` | 0140H | i8251, the console |
| `DISK` | 0150H | Drives A to D. An image is an 8" floppy of 256256 bytes or a hard disk of 8 MB |

`I` lists them on the board; see [Devices](../../docs/debugger.md#devices).

## Running

Type `L z8001/mandelbrot.hex` to load a program from the SD card, or `U` and paste the file.
Then `R` resets the CPU and `G` runs it. See [Running
one](../../docs/samples.md#running-one).

## Floating point

`fmandel_ffp` runs on the [Z8002's](../z8002) [fast floating
point](../../docs/samples.md#fast-floating-point), segmented, at `<<0>>5000H`. After the
program, load `z8001/ffp.hex`.

`fmandel_z8070` runs the Z8070 FPU's instructions on Zilog's emulator from CP/M-8000, loaded
apart. `make fmandel_z8070` downloads it and links it with its trap handler; then load
`z8001/z8070_fpe.hex` after the program.

## Operating systems

### CP/M-8000

The [Z8002's two versions](../z8002/README.md#cpm-8000-11), with the same programs. On the
Z8001 each program gets a 64 KB segment of its own.

```sh
make cpm8000-dsk
make -C .. sync-sd CARD=/run/media/$USER/<label> DISKS=1
```

The first command downloads the system and makes the disks, and the second copies them to
the [SD card](../../docs/samples.md#putting-them-on-an-sd-card). Then, on the board:

```
L z8001/cpm8001.hex
R
G
```

`make pcpm8000-dsk` builds version 1.2 on the board; its boot image is `z8001/pcpm8001.hex`.

Watch it:
[1.1](https://tgtakaoka.github.io/retro-bionic/play.html?cast=samples/z8001/cpm8000.cast),
[1.2](https://tgtakaoka.github.io/retro-bionic/play.html?cast=samples/z8001/pcpm8000.cast).
