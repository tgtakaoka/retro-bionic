# Z180 samples

For the Z180 and HD64180S; both also run [`samples/z80`](../z80)'s `mandelbrot`. The console
is the i8251 at 0140H.

| Program | What it is |
|---|---|
| `mandelbrot`, `arith`, `echo`, `echoir`, `echoitr` | The [shared samples](../../docs/samples.md#the-programs) |
| `fmandel_ffp` | `fmandel` on `ffp` |
| `arith_ffp` | Checks every routine of `ffp`, which it includes |
| `cpm80`, `cpm80bios` | CP/M 2.2's cold boot and BIOS |

## Devices

| Device | Address | What it is |
|---|---|---|
| `USART` | 0140H | i8251, the console |
| `DISK` | 0150H | Drives A to D. An image is an 8" floppy of 256256 bytes or a hard disk of 8 MB |

`I` lists them on the board; see [Devices](../../docs/debugger.md#devices).

## Running

Type `L z180/mandelbrot.hex` to load a program from the SD card, or `U` and paste the file.
Then `R` resets the CPU and `G` runs it. See [Running
one](../../docs/samples.md#running-one).

## Floating point

`fmandel_ffp` runs on the [Z80's](../z80) [fast floating
point](../../docs/samples.md#fast-floating-point), at 4000H. After the program, load
`z180/ffp.hex`.

## Operating systems

### CP/M 2.2

The [Z80's CP/M](../z80/README.md#cpm-22), with the same programs, on the Z180 and HD64180S.
The Z280 boots it too.

```sh
make cpm80-dsk
make -C .. sync-sd CARD=/run/media/$USER/<label> DISKS=1
```

The first command downloads the system and makes the disks, and the second copies them to
the [SD card](../../docs/samples.md#putting-them-on-an-sd-card). Then, on the board:

```
L z180/cpm80.hex
R
G
```

Watch it:
[Z180](https://tgtakaoka.github.io/retro-bionic/play.html?cast=samples/z180/cpm80.cast),
[Z280](https://tgtakaoka.github.io/retro-bionic/play.html?cast=samples/z280/cpm80.cast).
